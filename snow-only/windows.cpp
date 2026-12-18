#include "../src/overlay.h"
#include "../src/session.h"
#include "../src/startup.h"
#include "state.h"

namespace {
constexpr wchar_t title[] = L"SnowDay Snow";
constexpr wchar_t hostClass[] = L"SnowDaySnow.Host.v1";
enum { trayClick=WM_APP+1, showMenu, animate=1, checkDesktop, retryIcon };
enum { pauseSnow=10, login, disable, toggleMelt, level=20 };

int today() {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    return now.wYear*10000 + now.wMonth*100 + now.wDay;
}

struct App {
    HWND host=nullptr;
    snow::StartupShortcut startup;
    std::wstring ini;
    snow::Screens screens;
    NOTIFYICONDATAW icon{};
    UINT taskbar=0;
    bool watching=false, inMenu=false, suspended=false;
    int intensity=1, pausedDay=0;
    bool melting=true;
    ULONGLONG started=0;

    void error(const wchar_t* text) const {
        MessageBoxW(host,text,title,MB_OK|MB_ICONWARNING);
    }
    int read(const wchar_t* key,int fallback) const {
        return int(GetPrivateProfileIntW(L"Snow",key,fallback,ini.c_str()));
    }
    bool write(const wchar_t* key,int value) const {
        return WritePrivateProfileStringW(L"Snow",key,std::to_wstring(value).c_str(),ini.c_str())!=FALSE;
    }
    bool paths() {
        wchar_t path[32768];
        DWORD n=GetModuleFileNameW(nullptr,path,32768);
        if (!n || n>=32768) return false;
        startup.exe.assign(path,n);
        startup.dir=startup.exe.substr(0,startup.exe.find_last_of(L'\\'));
        if (SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_STARTUP|CSIDL_FLAG_CREATE,nullptr,SHGFP_TYPE_CURRENT,path)))
            startup.link=std::wstring(path)+L"\\SnowDay Snow.lnk";
        if (FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,path))) return false;
        std::wstring folder=std::wstring(path)+L"\\SnowDay Snow";
        if (!CreateDirectoryW(folder.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) return false;
        ini=folder+L"\\Settings.ini";
        return true;
    }
    bool registered() const { return startup.startup()==snow::StartupShortcut::Auto::enabled; }
    bool setLogin(bool enabled) {
        // Save the opt-out before removing the shortcut, so even a queued launch is harmless.
        if (!write(L"Login",enabled ? flakes::on : flakes::off)) {
            if (!enabled) startup.setStartup(false);
            error(L"Не удалось сохранить выбор автозапуска. Проверьте доступ к настройкам SnowDay Snow.");
            return false;
        }
        if (!startup.setStartup(enabled,title)) {
            if (enabled) write(L"Login",flakes::off);
            error(enabled ? L"Не удалось включить автозапуск. Проверьте ярлык SnowDay Snow в папке автозагрузки."
                          : L"Не удалось удалить ярлык SnowDay Snow из автозагрузки. Удалите его вручную.");
            return false;
        }
        return true;
    }
    void addIcon() {
        if (Shell_NotifyIconW(NIM_ADD,&icon) || Shell_NotifyIconW(NIM_MODIFY,&icon)) KillTimer(host,retryIcon);
        else SetTimer(host,retryIcon,3000,nullptr);
    }
    void start(flakes::Launch plan,int choice) {
        icon.cbSize=sizeof(icon);
        icon.hWnd=host;
        icon.uID=1;
        icon.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;
        icon.uCallbackMessage=trayClick;
        icon.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101));
        lstrcpynW(icon.szTip,title,128);
        addIcon();
        if (plan==flakes::Launch::registerOnce) setLogin(true);
        else if (choice==flakes::fresh) write(L"Login",flakes::on);
        intensity=std::clamp(read(L"Intensity",1),0,2);
        melting=read(L"Melting",1)!=0;
        pausedDay=read(L"PausedDay",0);
        refresh();
    }
    void clear() {
        KillTimer(host,animate);
        screens.all.clear();
    }
    void refresh(bool rebuild=false) {
        if (!watching) watching=WTSRegisterSessionNotification(host,NOTIFY_FOR_THIS_SESSION)!=FALSE;
        if (pausedDay && !flakes::paused(pausedDay,today())) {
            pausedDay=0;
            write(L"PausedDay",0);
        }
        if (suspended || pausedDay || snow::desktopState()!=snow::Arrival::Desktop::ready) {
            clear();
            // The calendar can roll over while the PC stays on overnight.
            SetTimer(host,checkDesktop,pausedDay ? 15000 : 2500,nullptr);
            return;
        }
        if (rebuild || screens.all.empty()) {
            screens.refresh(true,intensity);
            started=GetTickCount64();
            if (!screens.all.empty()) SetTimer(host,animate,33,nullptr);
        }
        if (!watching || screens.all.empty()) SetTimer(host,checkDesktop,2500,nullptr);
        else KillTimer(host,checkDesktop);
    }
    void tick() {
        float elapsed=float(GetTickCount64()-started)/1000.f;
        for (auto& overlay:screens.all) overlay->update(elapsed,1.f,melting);
    }
    void menu() {
        if (inMenu) return;
        inMenu=true;
        HMENU root=CreatePopupMenu(), levels=CreatePopupMenu();
        AppendMenuW(root,MF_STRING|MF_GRAYED,0,title);
        AppendMenuW(root,MF_SEPARATOR,0,nullptr);
        AppendMenuW(root,MF_STRING,pauseSnow,pausedDay ? L"Возобновить снег" : L"Приостановить до завтра");
        const wchar_t* names[]={L"Лёгкий снег",L"Снегопад",L"Метель"};
        for (int i=0;i<3;i++) AppendMenuW(levels,MF_STRING|(i==intensity ? MF_CHECKED : 0),level+i,names[i]);
        AppendMenuW(root,MF_POPUP,reinterpret_cast<UINT_PTR>(levels),L"Густота снега");
        AppendMenuW(root,MF_STRING|(melting ? MF_CHECKED : 0),toggleMelt,L"Прилипание и таяние снежинок");
        bool enabled=registered() && read(L"Login",flakes::off)==flakes::on;
        AppendMenuW(root,MF_STRING|(enabled ? MF_CHECKED : 0),login,L"Запускать при входе");
        AppendMenuW(root,MF_SEPARATOR,0,nullptr);
        AppendMenuW(root,MF_STRING,disable,L"Выключить насовсем");
        POINT pt{};
        GetCursorPos(&pt);
        SetForegroundWindow(host);
        int cmd=TrackPopupMenu(root,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,pt.x,pt.y,0,host,nullptr);
        PostMessageW(host,WM_NULL,0,0);
        DestroyMenu(root);
        if (cmd==disable) {
            clear();
            write(L"PausedDay",0);
            setLogin(false);
            PostMessageW(host,WM_CLOSE,0,0);
        } else if (cmd==login) setLogin(!enabled);
        else if (cmd==toggleMelt) {
            melting=!melting;
            if (!write(L"Melting",melting)) error(L"Не удалось сохранить настройку таяния снежинок.");
        } else if (cmd==pauseSnow) {
            pausedDay=pausedDay ? 0 : today();
            if (!write(L"PausedDay",pausedDay)) error(L"Не удалось сохранить паузу после перезапуска.");
            refresh();
        } else if (cmd>=level && cmd<level+3 && intensity!=cmd-level) {
            intensity=cmd-level;
            if (!write(L"Intensity",intensity)) error(L"Не удалось сохранить густоту снега.");
            refresh(true);
        }
        inMenu=false;
    }
    void stop() {
        clear();
        KillTimer(host,checkDesktop);
        KillTimer(host,retryIcon);
        if (watching) WTSUnRegisterSessionNotification(host);
        Shell_NotifyIconW(NIM_DELETE,&icon);
    }
} app;

LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (app.taskbar && msg==app.taskbar && app.host) { app.addIcon(); return 0; }
    switch (msg) {
    case WM_TIMER:
        if (wp==animate) app.tick();
        if (wp==checkDesktop) app.refresh();
        if (wp==retryIcon) app.addIcon();
        return 0;
    case WM_WTSSESSION_CHANGE:
        if (wp==WTS_SESSION_LOCK || wp==WTS_SESSION_LOGOFF ||
            wp==WTS_CONSOLE_DISCONNECT || wp==WTS_REMOTE_DISCONNECT) {
            app.clear();
            SetTimer(h,checkDesktop,2500,nullptr);
        } else app.refresh();
        return 0;
    case WM_POWERBROADCAST:
        if (wp==PBT_APMSUSPEND) { app.suspended=true; app.clear(); }
        if (wp==PBT_APMRESUMEAUTOMATIC || wp==PBT_APMRESUMESUSPEND) { app.suspended=false; app.refresh(); }
        return TRUE;
    case WM_DISPLAYCHANGE: if (app.host) app.refresh(true); return 0;
    case WM_TIMECHANGE: if (app.host) app.refresh(); return 0;
    case trayClick:
        if (lp==WM_LBUTTONUP || lp==WM_RBUTTONUP || lp==WM_CONTEXTMENU || lp==NIN_KEYSELECT)
            PostMessageW(h,showMenu,0,0);
        return 0;
    case showMenu: app.menu(); return 0;
    case WM_CLOSE: app.stop(); DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}

int run(HINSTANCE instance,bool automatic) {
    if (!app.paths()) {
        if (!automatic) app.error(L"Не удалось открыть папку настроек SnowDay Snow.");
        return 1;
    }
    int choice=app.read(L"Login",flakes::fresh);
    auto plan=flakes::plan(automatic,choice,app.registered());
    if (plan==flakes::Launch::exit) return 0;
    WNDCLASSW wc{};
    wc.hInstance=instance;
    wc.lpfnWndProc=DefWindowProcW;
    wc.lpszClassName=L"SnowDay.Flakes";
    if (!RegisterClassW(&wc)) return 1;
    wc.lpfnWndProc=proc;
    wc.lpszClassName=hostClass;
    if (!RegisterClassW(&wc)) return 1;
    app.taskbar=RegisterWindowMessageW(L"TaskbarCreated");
    app.host=CreateWindowExW(WS_EX_TOOLWINDOW,hostClass,title,WS_POPUP,0,0,0,0,nullptr,nullptr,instance,nullptr);
    if (!app.host) return 1;
    app.start(plan,choice);
    MSG msg{};
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return int(msg.wParam);
}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR args,int) {
    bool automatic=wcscmp(args,L"--startup")==0;
    HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\SnowDaySnow.v1");
    if (!mutex) return 1;
    if (GetLastError()==ERROR_ALREADY_EXISTS) {
        HWND previous=FindWindowW(hostClass,nullptr);
        if (!automatic && previous) PostMessageW(previous,showMenu,0,0);
        CloseHandle(mutex);
        return 0;
    }
    HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int status=run(instance,automatic);
    if (SUCCEEDED(hr)) CoUninitialize();
    CloseHandle(mutex);
    return status;
}
