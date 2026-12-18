#include "settings.h"
#include "session.h"
#include "overlay.h"
#include "player.h"
#include "panel.h"
#include <shellapi.h>
#include <cwchar>

namespace {
using namespace snow;
constexpr UINT trayEvent=WM_APP+10, showMenu=WM_APP+11;
constexpr wchar_t hostClass[]=L"SnowDay.Host.v1";
enum Command {
    Snow=1, MusicOn, Voice, Again, Next, Folder, AutoRun, Quiet, Close, Uninstall,
    OpenPlayer, StartShow, OnlySnow, Melting, Level=30, Duration=40, Volume=50
};
constexpr int durations[]={15,30,60,180,0};
constexpr int volumes[]={0,15,30,55,75,100};

Date localDate() {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    return {now.wYear,now.wMonth,now.wDay};
}
struct App {
    Settings prefs;
    Screens screens;
    Player player;
    bool onlySnow=false;  // A session toggle, never written to the INI file.
    Panel panel{prefs,player.library,onlySnow};
    bool watching=false, registered=false, automaticShow=false, oneShot=false;
    Arrival arrival;
    static constexpr UINT_PTR greetTimer=2, registerTimer=3;
    Date today=localDate();
    HWND host=nullptr;
    UINT taskbarCreated=0;
    NOTIFYICONDATAW icon{};
    ULONGLONG start=0, lastIconTry=0;
    bool inMenu=false, iconReady=false, warned=false, running=false;
    std::wstring title, folder;

    void error(const wchar_t* message) {
        MessageBoxW(host,message,L"SnowDay",MB_OK|MB_ICONWARNING|MB_SETFOREGROUND);
    }
    bool save() {
        if (prefs.save()) return true;
        if (!warned) {
            warned=true;
            error(L"Настройки не сохранились. Перенесите SnowDay.exe в папку, где можно создавать файлы, и откройте снова.");
        }
        return false;
    }
    void startup(bool enable) {
        if (!prefs.setStartup(enable))
            error(L"Не удалось изменить ярлык. Проверьте папку автозагрузки (Win + R → shell:startup). Ярлыки других копий SnowDay не изменяются.");
    }
    void selectDay([[maybe_unused]] bool automatic) {
        today=localDate();
        int source=std::clamp(prefs.read(L"Source",0),0,2);
#ifdef SNOWDAY_PERSONAL
        if (automatic && (today.newYear() || (today.month==12 && today.day==31))) source=Library::Songs;
#endif
        chooseToday(source);
    }
    bool configure(bool automatic) {
        if (!prefs.load()) return false;
        folder=prefs.dir+L"\\music";
        if (!automatic && prefs.first) {
            int reply=MessageBoxW(nullptr,
                L"Включить поздравление при входе в Windows?\n\n"
                L"С 1 декабря по 1 января поздравление прозвучит после первого входа или разблокировки за день. "
                L"Музыку, снег и автозапуск можно выключить через снежинку рядом с часами.\n\n"
                L"SnowDay останется в трее и будет ждать следующей разблокировки. Сейчас откроется плеер.",
                L"SnowDay  ·  Первый запуск",MB_YESNO|MB_ICONINFORMATION|MB_SETFOREGROUND);
            if (save() && reply==IDYES) startup(true);
        }
        return true;
    }
    void addIcon(bool refresh=false) {
        int n=localDate().daysLeft();
        title=n ? L"До Нового года "+std::to_wstring(n)+L" "+unit(n) : L"С Новым годом!";
        icon.cbSize=sizeof(icon); icon.hWnd=host; icon.uID=1;
        icon.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;
        icon.uCallbackMessage=trayEvent;
        icon.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101));
        lstrcpynW(icon.szTip,(L"SnowDay  ·  "+title).c_str(),128);
        iconReady=(refresh && iconReady && Shell_NotifyIconW(NIM_MODIFY,&icon)) ||
                  Shell_NotifyIconW(NIM_ADD,&icon)!=FALSE;
        lastIconTry=GetTickCount64();
    }
    void setDuration() {
        player.mix.end=int64_t(prefs.seconds)*rate;
    }
    void stopGreeting() {
        if (!running) return;
        running=automaticShow=false;
        player.stop();
        if (!onlySnow) {
            KillTimer(host,1);
            screens.all.clear();
        }
    }
    void toggleOnlySnow() {
        cancelArrival();
        stopGreeting();
        oneShot=false;
        if (!onlySnow) panel.hide();
        else panel.stop();
        onlySnow=!onlySnow;
        if (onlySnow) {
            screens.refresh(true,prefs.intensity);
            start=GetTickCount64();
            if (screens.all.empty() || !SetTimer(host,1,40,nullptr)) {
                onlySnow=false;
                screens.all.clear();
                error(L"Не удалось включить снежинки. Проверьте подключение экрана.");
            }
        } else {
            KillTimer(host,1);
            screens.all.clear();
        }
        panel.update();
    }
    void chooseToday(int source) {
        panel.stop();
        today=localDate();
        player.library.load(folder,source);
        panel.track=player.library.today(today);
        panel.day=today.daysLeft();
        if (panel.win) panel.populate();
    }
    void openPanel() {
        cancelArrival();
        oneShot=false;
        stopGreeting();
        if (!panel.win || today.key()!=localDate().key()) selectDay(false);
        if (!panel.open(host)) { error(L"Не удалось открыть плеер SnowDay."); exitApp(); }
    }
    void cancelArrival() {
        KillTimer(host,greetTimer);
        arrival.cancel();
    }
    void watchSession() {
        KillTimer(host,registerTimer);
        watching=!oneShot && prefs.startup()==Settings::Auto::enabled;
        if (!watching) {
            cancelArrival();
            if (registered) WTSUnRegisterSessionNotification(host);
            registered=false;
        } else if (!registered) {
            registered=WTSRegisterSessionNotification(host,NOTIFY_FOR_THIS_SESSION)!=FALSE;
            // Remote Desktop Services may still be starting at logon.
            if (!registered) SetTimer(host,registerTimer,5000,nullptr);
        }
    }
    void arrived() {
        if (!watching || running) return;
        addIcon(true);
        if (arrival.arm(localDate(),prefs.last,prefs.skipped,GetTickCount64()) &&
            !SetTimer(host,greetTimer,Arrival::delayMs,nullptr)) arrival.cancel();
    }
    void tryGreeting() {
        KillTimer(host,greetTimer);
        if (!arrival.day) return;
        if (!watching || running || prefs.startup()!=Settings::Auto::enabled) {
            cancelArrival();
            return;
        }
        auto state=registered ? desktopState() : Arrival::Desktop::unavailable;
        auto date=localDate();
        auto action=arrival.check(date,prefs.last,prefs.skipped,GetTickCount64(),state);
        if (action==Arrival::Action::retry) {
            if (!SetTimer(host,greetTimer,500,nullptr)) arrival.cancel();
        } else if (action==Arrival::Action::play) {
            selectDay(true);
            // A music folder may be slow. Recheck before any sound or overlay.
            if (date.key()!=today.key() || localDate().key()!=today.key() ||
                !today.shouldGreet(prefs.last,prefs.skipped) || desktopState()!=Arrival::Desktop::ready) return;
            begin(true);
        }
    }
    void sessionInactive() {
        cancelArrival();
        if (automaticShow) stopGreeting();
    }
    void launch(bool automatic,bool showNow) {
        oneShot=showNow;
        watchSession();
        if (automatic) {
            // A disabled or stale shortcut must not leave a resident process.
            if (!watching) { exitApp(); return; }
            arrived();
            return;
        }
        addIcon();
        if (showNow) { selectDay(false); begin(); }
        else openPanel();
    }
    void begin(bool automatic=false) {
        cancelArrival();
        automaticShow=automatic;
        panel.hide();
        int track=panel.track, day=panel.day;
        if (!onlySnow) screens.refresh(prefs.snowing,prefs.intensity);
        player.mix.playSpeech=prefs.voice;
        player.mix.playMusic=prefs.music;
        player.mix.volume=prefs.volume;
        setDuration();
        bool sound=player.start(host,today,track,day);
        start=GetTickCount64();
        running=true;
        if (automatic && (!screens.all.empty() || (sound && (prefs.music || prefs.voice)))) {
            prefs.last=today.key();
            prefs.write(L"LastGreeting",prefs.last);
        }
        if (!sound && (prefs.music || prefs.voice)) title+=L"  ·  Нет звука";
        if (prefs.snowing && screens.all.empty()) title+=L"  ·  Снег недоступен";
        if (!SetTimer(host,1,33,nullptr)) PostMessageW(host,WM_CLOSE,0,0);
    }
    void tick() {
        if (!running && !onlySnow) return;
        ULONGLONG now=GetTickCount64();
        if (!iconReady && now-lastIconTry>=2000) addIcon();
        float t=float(now-start)/1000.f;
        if (running && prefs.seconds && t>=prefs.seconds) {
            if (inMenu) return;
            if (oneShot) exitApp();
            else if (!automaticShow) openPanel();
            else {
                stopGreeting();
                if (!watching && !onlySnow) exitApp();
            }
            return;
        }
        float opacity=onlySnow ? 1.f : fade(t/1.35f)*(prefs.seconds?fade((prefs.seconds-t)/2.f):1.f);
        for (auto& screen:screens.all) screen->update(t,opacity,prefs.melting);
        if (running) player.updateVolume();
    }
    void exitApp() { PostMessageW(host,WM_CLOSE,0,0); }
    void apply(int cmd) {
        switch(cmd) {
        case OpenPlayer: openPanel(); return;
        case StartShow:
            if (!running) {
                if (!panel.win || today.key()!=localDate().key()) selectDay(false);
                begin();
            }
            return;
        case OnlySnow: toggleOnlySnow(); return;
        case Melting: prefs.melting=!prefs.melting; break;
        case Snow:
            prefs.snowing=!prefs.snowing;
            if (running && !onlySnow) screens.refresh(prefs.snowing,prefs.intensity);
            break;
        case MusicOn:
            prefs.music=!prefs.music;
            player.music(prefs.music);
            break;
        case Voice:
            prefs.voice=!prefs.voice;
            player.mix.playSpeech=prefs.voice;
            if (prefs.voice) player.mix.restartVoice();
            break;
        case Again:
            player.mix.playSpeech=prefs.voice=true;
            player.mix.restartVoice();
            break;
        case Next:
            prefs.music=true;
            player.skip();
            break;
        case Folder:
            if ((!CreateDirectoryW(folder.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) ||
                reinterpret_cast<INT_PTR>(ShellExecuteW(host,L"open",folder.c_str(),nullptr,nullptr,SW_SHOW))<=32)
                error(L"Не удалось открыть папку music рядом с SnowDay.exe.");
            return;
        case AutoRun:
            startup(prefs.startup()!=Settings::Auto::enabled);
            watchSession();
            panel.refreshLogin();
            if (!watching && !running && !onlySnow && !IsWindowVisible(panel.win)) exitApp();
            return;
        case Quiet:
            prefs.skipped=localDate().key();
            save();
            cancelArrival();
            onlySnow=false;
            stopGreeting();
            KillTimer(host,1);
            screens.all.clear();
            panel.hide();
            if (!watching) exitApp();
            return;
        case Close:
            exitApp(); return;
        case Uninstall:
            if (MessageBoxW(host,L"Убрать ярлык автозапуска, удалить настройки и закрыть SnowDay?\n\n"
                L"Затем можно удалить SnowDay.exe. Ваша музыка останется на месте.",
                L"Подготовить к удалению",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES) {
                if (prefs.startup()==Settings::Auto::enabled && !prefs.setStartup(false)) {
                    error(L"Не удалось убрать ярлык. Проверьте папку shell:startup."); return;
                }
                if (!DeleteFileW(prefs.ini.c_str()) && GetLastError()!=ERROR_FILE_NOT_FOUND)
                    error(L"Не удалось удалить SnowDay.ini из папки приложения.");
                exitApp();
            }
            return;
        default:
            if (cmd>=Level && cmd<Level+3) {
                if (!onlySnow) prefs.snowing=true;
                prefs.intensity=cmd-Level;
                if (running || onlySnow) screens.refresh(true,prefs.intensity);
            } else if (cmd>=Duration && cmd<Duration+5) {
                prefs.seconds=durations[cmd-Duration];
                setDuration();
            } else if (cmd>=Volume && cmd<Volume+6) {
                prefs.volume=volumes[cmd-Volume];
                player.mix.volume=prefs.volume; player.updateVolume();
            } else return;
        }
        save();
        if (!running) { panel.preview.adjust(prefs.volume); panel.update(); }
    }
    void menu() {
        if (inMenu) return;
        if (!running && today.key()!=localDate().key()) addIcon(true);
        inMenu=true;
        HMENU root=CreatePopupMenu();
        auto item=[](HMENU parent,UINT id,const wchar_t* label,bool on=false) {
            AppendMenuW(parent,MF_STRING|(on?MF_CHECKED:0),id,label);
        };
        auto sub=[root](const wchar_t* label) {
            HMENU child=CreatePopupMenu();
            AppendMenuW(root,MF_POPUP,reinterpret_cast<UINT_PTR>(child),label);
            return child;
        };
        auto sep=[root]() { AppendMenuW(root,MF_SEPARATOR,0,nullptr); };
        AppendMenuW(root,MF_STRING|MF_GRAYED,0,title.c_str());
        sep();
        item(root,OnlySnow,onlySnow?L"Выключить снежинки":L"Включить снежинки без звука");
        item(root,OpenPlayer,running?L"Остановить и открыть плеер":L"Открыть плеер");
        if (!running) item(root,StartShow,L"Запустить поздравление");
        sep();
        item(root,Snow,L"Снег в поздравлении",prefs.snowing);
        HMENU flakes=sub(L"Густота снега");
        const wchar_t* levels[]={L"Лёгкий снег",L"Снегопад",L"Метель"};
        for (int i=0;i<3;++i) item(flakes,Level+i,levels[i],prefs.intensity==i);
        item(root,Melting,L"Прилипание и таяние снежинок",prefs.melting);
        HMENU length=sub(L"Длительность поздравления");
        const wchar_t* names[]={L"15 секунд",L"30 секунд",L"1 минута",L"3 минуты",L"До выхода"};
        for (int i=0;i<5;++i) item(length,Duration+i,names[i],prefs.seconds==durations[i]);
        sep();
        item(root,MusicOn,L"Музыка в поздравлении",prefs.music);
        if (running) item(root,Next,L"Следующая мелодия");
        item(root,Folder,L"Открыть папку для MP3");
        item(root,Voice,L"Голос в поздравлении",prefs.voice);
        if (running) item(root,Again,L"Повторить поздравление");
        HMENU volume=sub(L"Громкость");
        for (int i=0;i<6;++i) item(volume,Volume+i,(std::to_wstring(volumes[i])+L" %").c_str(),prefs.volume==volumes[i]);
        sep();
        item(root,AutoRun,L"Запускать при входе в Windows",prefs.startup()==Settings::Auto::enabled);
        item(root,Quiet,L"Выключить до завтра");
        item(root,Uninstall,L"Подготовить к удалению…");
        sep();
        item(root,Close,L"Выход");
        POINT pt{};
        GetCursorPos(&pt);
        SetForegroundWindow(host);
        int cmd=TrackPopupMenu(root,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,pt.x,pt.y,0,host,nullptr);
        PostMessageW(host,WM_NULL,0,0);
        DestroyMenu(root);
        if (cmd) apply(cmd);
        inMenu=false;
    }
    void stop() {
        cancelArrival();
        KillTimer(host,registerTimer);
        if (registered) WTSUnRegisterSessionNotification(host);
        running=onlySnow=false;
        KillTimer(host,1);
        player.stop();
        screens.all.clear();
        panel.close();
        Shell_NotifyIconW(NIM_DELETE,&icon);
    }
};
App app;

LRESULT CALLBACK WindowProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==app.taskbarCreated && app.taskbarCreated && app.host) { app.addIcon(); return 0; }
    switch (msg) {
    case playSelection:
        if (!app.running) {
            if (!wp) app.begin();
            else {
                app.chooseToday(int(lp));
                if (wp==2) app.prefs.write(L"Source",app.player.library.source);
            }
        }
        return 0;
    case panelClosed:
        if (!app.watching && !app.onlySnow) app.exitApp();
        return 0;
    case toggleStartup: app.apply(AutoRun); return 0;
    case toggleSnow: app.apply(OnlySnow); return 0;
    case openMusicFolder: app.apply(Folder); return 0;
    case WM_APP+14: app.openPanel(); return 0;
    case MM_WOM_DONE:
        app.player.done(reinterpret_cast<WAVEHDR*>(lp)); return 0;
    case WM_WTSSESSION_CHANGE:
        if (wp==WTS_SESSION_UNLOCK || wp==WTS_SESSION_LOGON) app.arrived();
        else if (wp==WTS_SESSION_LOCK || wp==WTS_SESSION_LOGOFF ||
                 wp==WTS_CONSOLE_DISCONNECT || wp==WTS_REMOTE_DISCONNECT) app.sessionInactive();
        return 0;
    case WM_POWERBROADCAST:
        if (wp==PBT_APMSUSPEND) app.sessionInactive();
        return TRUE;
    case WM_TIMER:
        if (wp==1) app.tick();
        else if (wp==App::greetTimer) app.tryGreeting();
        else if (wp==App::registerTimer) app.watchSession();
        return 0;
    case WM_TIMECHANGE:
        app.addIcon(true);
        return 0;
    case WM_DISPLAYCHANGE:
        if (app.running || app.onlySnow)
            app.screens.refresh(app.onlySnow || app.prefs.snowing,app.prefs.intensity);
        return 0;
    case trayEvent:
        if (lp==WM_LBUTTONUP || lp==WM_RBUTTONUP || lp==WM_CONTEXTMENU || lp==NIN_KEYSELECT)
            PostMessageW(h,showMenu,0,0);
        return 0;
    case showMenu: app.menu(); return 0;
    case WM_CLOSE:
        app.stop(); DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}

int run(HINSTANCE instance,bool automatic,bool showNow) {
    if (!app.configure(automatic)) return 0;
    WNDCLASSW wc{};
    wc.hInstance=instance;
    wc.lpfnWndProc=DefWindowProcW;
    wc.lpszClassName=L"SnowDay.Flakes";
    if (!RegisterClassW(&wc)) return 1;
    wc.lpfnWndProc=WindowProc;
    wc.lpszClassName=hostClass;
    if (!RegisterClassW(&wc)) return 2;
    app.taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    app.host=CreateWindowExW(WS_EX_TOOLWINDOW,hostClass,L"SnowDay",WS_POPUP,0,0,0,0,nullptr,nullptr,instance,nullptr);
    if (!app.host) return 3;
    app.launch(automatic,showNow);
    MSG msg{};
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        if (app.panel.win && !app.running && IsDialogMessageW(app.panel.win,&msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return int(msg.wParam);
}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR args,int) {
    bool automatic=wcscmp(args,L"--startup")==0;
    HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\SnowDay.378fd6fe-v1");
    if (!mutex) return 1;
    if (GetLastError()==ERROR_ALREADY_EXISTS) {
        if (!automatic) {
            HWND previous=FindWindowW(hostClass,nullptr);
            if (previous) PostMessageW(previous,WM_APP+14,0,0);
        }
        CloseHandle(mutex); return 0;
    }
    HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int status=run(instance,automatic,wcscmp(args,L"--show")==0);
    if (SUCCEEDED(hr)) CoUninitialize();
    CloseHandle(mutex);
    return status;
}
