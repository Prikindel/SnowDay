#pragma once
#include "preview.h"
#include "settings.h"
#include <commctrl.h>

namespace snow {
constexpr UINT playSelection=WM_APP+12, toggleStartup=WM_APP+13, toggleSnow=WM_APP+15, openMusicFolder=WM_APP+16, panelClosed=WM_APP+17;
#ifdef SNOWDAY_PERSONAL
constexpr wchar_t panelName[]=L"SnowDay Personal", panelClass[]=L"SnowDay.Personal.Panel";
constexpr wchar_t voiceLabel[]=L"Голос  ·  Света";
#else
constexpr wchar_t panelName[]=L"SnowDay", panelClass[]=L"SnowDay.Panel";
constexpr wchar_t voiceLabel[]=L"Голос  ·  Дмитрий";
#endif
struct Panel {
    enum Control { Source=100, Song, Line, Back=110, Play, Forward, All,
                   BackVoice=120, PlayVoice, ForwardVoice, AllVoice,
                   Seek=130, Loudness, Today, Start, Login, Silent };
    Settings& prefs;
    Library& library;
    const bool& onlySnow;
    HWND host=nullptr, win=nullptr;
    Preview preview;
    int track=0, day=0, playing=0;
    bool sequence=false, dragging=false, login=false;
    int dpi=96;
    HFONT normal=nullptr, bold=nullptr, large=nullptr, title=nullptr;
    HBITMAP landscape=nullptr;
    HBRUSH dark=CreateSolidBrush(RGB(16,28,44)), field=CreateSolidBrush(RGB(45,62,82));
    static constexpr COLORREF ice=RGB(145,222,252), white=RGB(248,252,255), muted=RGB(177,202,226);
    Panel(Settings& settings,Library& lib,const bool& snow):prefs(settings),library(lib),onlySnow(snow) {}
    ~Panel() { DeleteObject(dark); DeleteObject(field); }
    static std::wstring dayText(int n) {
        return n ? std::to_wstring(n)+L" "+unit(n) : L"С Новым годом!";
    }
    static std::wstring clockText(int ms) {
        int seconds=ms/1000;
        return std::to_wstring(seconds/60)+L":"+(seconds%60<10 ? L"0" : L"")+std::to_wstring(seconds%60);
    }
    int px(int v) const { return MulDiv(v,dpi,96); }
    HWND child(int id) const { return GetDlgItem(win,id); }
    LRESULT send(int id,UINT msg,WPARAM wp=0,LPARAM lp=0) const {
        return SendMessageW(child(id),msg,wp,lp);
    }
    RECT rect(int x,int y,int w,int h) const { return {px(x),px(y),px(x+w),px(y+h)}; }
    void text(HDC dc,RECT r,const std::wstring& s,HFONT font,COLORREF color,bool center=false) const {
        HGDIOBJ old=SelectObject(dc,font);
        SetTextColor(dc,color);
        SetBkMode(dc,TRANSPARENT);
        DrawTextW(dc,s.c_str(),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX|(center?DT_CENTER:DT_LEFT));
        SelectObject(dc,old);
    }
    void rounded(HDC dc,RECT r,int radius,COLORREF color) const {
        HGDIOBJ oldBrush=SelectObject(dc,GetStockObject(DC_BRUSH));
        HGDIOBJ oldPen=SelectObject(dc,GetStockObject(NULL_PEN));
        SetDCBrushColor(dc,color);
        RoundRect(dc,r.left,r.top,r.right+1,r.bottom+1,px(radius*2),px(radius*2));
        SelectObject(dc,oldBrush); SelectObject(dc,oldPen);
    }
    void paint(HDC dc) const {
        RECT client{}; GetClientRect(win,&client); FillRect(dc,&client,dark);
        if (landscape) {
            HDC source=CreateCompatibleDC(dc);
            auto old=SelectObject(source,landscape);
            BITMAP bm{}; GetObjectW(landscape,sizeof(bm),&bm);
            SetStretchBltMode(dc,HALFTONE);
            SetBrushOrgEx(dc,0,0,nullptr);
            StretchBlt(dc,0,0,px(648),px(180),source,0,0,bm.bmWidth,bm.bmHeight,SRCCOPY);
            SelectObject(source,old); DeleteDC(source);
        }
        text(dc,rect(30,34,322,59),L"SnowDay",title,white);
        text(dc,rect(33,94,347,31),dayText(day)+(day ? L" до Нового года" : L""),large,ice);
        text(dc,rect(33,133,400,25),library.name(track),bold,white);
        for (int y : {183,272}) rounded(dc,rect(26,y,596,81),16,RGB(27,44,66));
        text(dc,rect(42,190,84,24),L"Музыка",bold,white);
        text(dc,rect(42,279,215,24),voiceLabel,bold,white);
        text(dc,rect(30,365,45,29),clockText(preview.position()),normal,muted);
        text(dc,rect(347,365,51,29),clockText(preview.length?preview.length:60000),normal,muted);
        text(dc,rect(408,365,90,29),L"Громкость",normal,muted);
        text(dc,rect(338,472,287,28),L"Раз в день с 1 декабря по 1 января",normal,muted,true);
    }
    void drawButton(const DRAWITEMSTRUCT& d) const {
        int id=d.CtlID;
        RECT r=d.rcItem;
        HDC dc=d.hDC;
        bool play=id==Play || id==PlayVoice;
        bool nav=id==Back || id==Forward || id==BackVoice || id==ForwardVoice;
        bool accent=id==Start || play;
        bool down=(d.itemState&ODS_SELECTED)!=0;
        FillRect(dc,&r,id>=Back && id<=AllVoice ? rowBrush() : dark);
        if (id==Login) {
            rounded(dc,rect(1,6,18,18),4,login?ice:RGB(53,73,97));
            if (login) text(dc,rect(1,4,18,20),L"✓",bold,RGB(14,39,62),true);
            r.left+=px(27);
        } else if (!nav || down) {
            rounded(dc,r,play?23:11,accent?(down?RGB(91,187,226):ice):(down?RGB(60,85,110):RGB(45,62,82)));
        }
        COLORREF ink=accent?RGB(12,46,68):white;
        if (play || nav) {
            int x=(r.left+r.right)/2, y=(r.top+r.bottom)/2;
            auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
            auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
            SetDCBrushColor(dc,ink);
            int sign=(id==Back || id==BackVoice)?-1:1;
            if (play && playing==(id==Play?1:2)) {
                Rectangle(dc,x-px(7),y-px(7),x+px(7),y+px(7));
            } else {
                int w=px(play?8:6)*sign, h=px(play?9:7);
                POINT triangle[]={{x-w,y-h},{x+w,y},{x-w,y+h}};
                Polygon(dc,triangle,3);
                if (nav) Rectangle(dc,x+w-px(1),y-h,x+w+px(2),y+h);
            }
            SelectObject(dc,brush); SelectObject(dc,pen);
        } else {
            wchar_t caption[128]{}; GetWindowTextW(d.hwndItem,caption,128);
            text(dc,r,caption,id==Login?normal:bold,ink,id!=Login);
        }
        if (d.itemState&ODS_FOCUS) { InflateRect(&r,-px(4),-px(4)); DrawFocusRect(dc,&r); }
    }
    HBRUSH rowBrush() const {
        static HBRUSH row=CreateSolidBrush(RGB(27,44,66));
        return row;
    }
    void setFont(HFONT& font,int height,int weight) {
        if (font) DeleteObject(font);
        font=CreateFontW(-px(height),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    }
    void layout() {
        setFont(normal,15,FW_NORMAL); setFont(bold,16,FW_SEMIBOLD);
        setFont(large,21,FW_SEMIBOLD); setFont(title,46,FW_BOLD);
        auto add=[&](int id,int x,int y,int w,int h,const wchar_t* name,
                     const wchar_t* cls=L"BUTTON",DWORD style=BS_OWNERDRAW) {
            HWND item=child(id);
            if (!item) item=CreateWindowExW(0,cls,name,WS_VISIBLE|WS_CHILD|WS_TABSTOP|style,
                0,0,0,0,win,reinterpret_cast<HMENU>(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
            SendMessageW(item,WM_SETFONT,WPARAM(normal),TRUE);
            MoveWindow(item,px(x),px(y),px(w),px(h),TRUE);
        };
        auto combo=[&](int id,int x,int y,int w) {
            add(id,x,y,w,300,L"",L"COMBOBOX",CBS_DROPDOWNLIST|WS_VSCROLL|CBS_NOINTEGRALHEIGHT);
            send(id,CB_SETDROPPEDWIDTH,px(id==Song?490:w));
        };
        combo(Source,126,190,139);
        for (int v=0; v<2; ++v) {
            int y=183+89*v, base=v?BackVoice:Back;
            combo(v?Line:Song,42,y+41,223);
            add(base,273,y+20,34,41,L"Предыдущая запись");
            add(base+1,312,y+18,46,46,L"Слушать");
            add(base+2,363,y+20,34,41,L"Следующая запись");
            add(base+3,411,y+20,192,42,L"Слушать все");
        }
        add(Seek,71,368,269,23,L"Позиция",TRACKBAR_CLASSW,TBS_NOTICKS);
        add(Loudness,492,368,128,23,L"Громкость",TRACKBAR_CLASSW,TBS_NOTICKS);
        send(Loudness,TBM_SETRANGE,TRUE,MAKELONG(0,100));
        send(Loudness,TBM_SETPOS,TRUE,prefs.volume);
        add(Today,27,410,132,47,L"Сегодня");
        add(Silent,169,410,178,47,L"Только снег");
        add(Start,357,410,264,47,L"Поздравление");
        add(Login,29,471,300,30,L"Запускать при входе в Windows");
    }
    void update() {
        if (!win) return;
        send(Source,CB_SETCURSEL,library.source);
        send(Song,CB_SETCURSEL,track); send(Line,CB_SETCURSEL,day);
        for (int i=0;i<2;++i) {
            bool active=playing==i+1;
            SetWindowTextW(child(i?PlayVoice:Play),active?L"Остановить":L"Слушать");
            std::wstring label=active && sequence?L"Остановить":L"Слушать все "+std::to_wstring(i?366:library.count());
            SetWindowTextW(child(i?AllVoice:All),label.c_str());
        }
        SetWindowTextW(child(Silent),onlySnow?L"Выключить снег":L"Только снег");
        std::wstring start=L"Поздравление  ·  ";
        if (!prefs.seconds) start+=L"до выхода";
        else if (prefs.seconds%60==0) start+=std::to_wstring(prefs.seconds/60)+L" мин";
        else start+=std::to_wstring(prefs.seconds)+L" сек";
        SetWindowTextW(child(Start),start.c_str());
        EnableWindow(child(Seek),playing!=0);
        send(Seek,TBM_SETRANGEMAX,TRUE,std::max(1,preview.length));
        send(Seek,TBM_SETPOS,TRUE,preview.position());
        send(Loudness,TBM_SETPOS,TRUE,prefs.volume);
        RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
    }
    void refreshLogin() {
        if (!win) return;
        login=prefs.startup()==Settings::Auto::enabled;
        InvalidateRect(child(Login),nullptr,FALSE);
    }
    void stop() {
        if (win) KillTimer(win,2);
        preview.stop(); playing=0; sequence=dragging=false;
    }
    void populate() {
        send(Song,CB_RESETCONTENT);
        for (int i=0;i<library.count();++i)
            send(Song,CB_ADDSTRING,0,LPARAM(library.name(i).c_str()));
        update(); refreshLogin();
    }
    void listen(int mode,bool all) {
        stop();
        if (!preview.play(library,mode==2,mode==2?day:track,prefs.volume)) {
            stop(); update();
            MessageBoxW(win,L"Не удалось воспроизвести запись. Проверьте файл и устройство вывода звука.",
                        L"SnowDay",MB_ICONWARNING);
            return;
        }
        playing=mode; sequence=all;
        SetTimer(win,2,150,nullptr);
        update();
    }
    void tick() {
        if (!playing || dragging) return;
        if (preview.finished()) {
            int& current=playing==2?day:track;
            if (sequence && current+1<(playing==2?366:library.count())) {
                ++current;
                listen(playing,true);
            } else { stop(); update(); }
            return;
        }
        send(Seek,TBM_SETPOS,TRUE,preview.position());
        RECT r=rect(28,364,42,31); InvalidateRect(win,&r,FALSE);
    }
    void command(int id,int event) {
        if (id==Song || id==Line || id==Source) {
            if (event!=CBN_SELCHANGE) return;
            int n=int(send(id,CB_GETCURSEL));
            if (n<0) return;
            if (id==Source) {
#ifndef SNOWDAY_PERSONAL
                if (n==Library::Holiday) {
                    send(Source,CB_SETCURSEL,library.source);
                    SendMessageW(host,openMusicFolder,0,0);
                    return;
                }
#endif
                SendMessageW(host,playSelection,2,n);
                return;
            }
            (id==Song?track:day)=n;
            if (playing==(id==Song?1:2)) listen(playing,false);
            else update();
        } else if ((id>=Back && id<=All) || (id>=BackVoice && id<=AllVoice)) {
            int mode=id>=BackVoice?2:1;
            int action=id-(mode==1?Back:BackVoice);
            int& current=mode==1?track:day;
            int count=mode==1?library.count():366;
            if (action==0 || action==2) {
                current=(current+count+action-1)%count;
                listen(mode,playing==mode && sequence);
            } else if (playing==mode && (action==1 || sequence)) { stop(); update(); }
            else {
                if (action==3) current=0;
                listen(mode,action==3);
            }
        } else if (id==Today) SendMessageW(host,playSelection,1,library.source);
        else if (id==Start) SendMessageW(host,playSelection,0,0);
        else if (id==Login) SendMessageW(host,toggleStartup,0,0);
        else if (id==Silent) SendMessageW(host,toggleSnow,0,0);
        else if (id==IDCANCEL) PostMessageW(win,WM_CLOSE,0,0);
    }
    void scroll(HWND slider,int code) {
        int pos=int(SendMessageW(slider,TBM_GETPOS,0,0));
        if (slider==child(Loudness)) {
            prefs.volume=pos;
            if (code!=TB_THUMBTRACK || playing==1) preview.adjust(pos);
            if (code!=TB_THUMBTRACK) prefs.write(L"Volume",pos);
        } else if (slider==child(Seek) && playing) {
            dragging=(code==TB_THUMBTRACK);
            if (!dragging && code!=TB_ENDTRACK && !preview.seek(pos,prefs.volume)) { stop(); update(); }
        }
    }
    static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
        if (msg==WM_NCCREATE) {
            auto* p=static_cast<Panel*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            SetWindowLongPtrW(h,GWLP_USERDATA,LONG_PTR(p)); p->win=h;
        }
        auto p=reinterpret_cast<Panel*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if (p) switch(msg) {
        case WM_CLOSE:
            p->hide();
            PostMessageW(p->host,panelClosed,0,0);
            return 0;
        case WM_TIMER: if (wp==2) p->tick(); return 0;
        case WM_COMMAND: p->command(LOWORD(wp),HIWORD(wp)); return 0;
        case WM_HSCROLL: p->scroll(HWND(lp),LOWORD(wp)); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT paint{}; auto dc=BeginPaint(h,&paint);
            p->paint(dc); EndPaint(h,&paint); return 0;
        }
        case WM_DRAWITEM: p->drawButton(*reinterpret_cast<DRAWITEMSTRUCT*>(lp)); return TRUE;
        case WM_CTLCOLORLISTBOX: case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: {
            bool slider=HWND(lp)==p->child(Seek) || HWND(lp)==p->child(Loudness);
            SetTextColor(HDC(wp),white); SetBkColor(HDC(wp),slider?RGB(16,28,44):RGB(45,62,82));
            return LRESULT(slider?p->dark:p->field);
        }
        case WM_DPICHANGED: {
            auto r=reinterpret_cast<RECT*>(lp); p->dpi=HIWORD(wp);
            SetWindowPos(h,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
            p->layout(); p->update(); return 0;
        }
        }
        return DefWindowProcW(h,msg,wp,lp);
    }
    bool open(HWND owner) {
        host=owner;
        if (!win) {
            INITCOMMONCONTROLSEX init{sizeof(init),ICC_BAR_CLASSES};
            InitCommonControlsEx(&init);
            WNDCLASSW cls{}; cls.hInstance=GetModuleHandleW(nullptr);
            cls.lpszClassName=panelClass;
            cls.hIcon=LoadIconW(cls.hInstance,MAKEINTRESOURCEW(101));
            cls.hCursor=LoadCursorW(nullptr,IDC_ARROW); cls.lpfnWndProc=proc;
            if (!RegisterClassW(&cls)) return false;
            DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
            if (!CreateWindowExW(0,cls.lpszClassName,panelName,style,CW_USEDEFAULT,CW_USEDEFAULT,
                    648,520,nullptr,nullptr,cls.hInstance,this)) return false;
            dpi=GetDpiForWindow(win);
            RECT r=rect(0,0,648,520);
            AdjustWindowRectExForDpi(&r,style,FALSE,0,dpi);
            MONITORINFO mon{}; mon.cbSize=sizeof(mon);
            GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mon);
            auto a=mon.rcWork;
            int w=r.right-r.left, h=r.bottom-r.top;
            SetWindowPos(win,nullptr,(a.left+a.right-w)/2,std::max(a.top,(a.top+a.bottom-h)/2),
                         w,h,SWP_NOZORDER|SWP_NOACTIVATE);
            landscape=LoadBitmapW(cls.hInstance,MAKEINTRESOURCEW(301));
            layout();
#ifdef SNOWDAY_PERSONAL
            for (auto s : {L"Песни",L"Мелодии",L"Встроенные"}) send(Source,CB_ADDSTRING,0,LPARAM(s));
#else
            for (auto s : {L"Свои MP3",L"Папка MP3…",L"Встроенные"}) send(Source,CB_ADDSTRING,0,LPARAM(s));
#endif
            for (int i=0;i<366;++i) send(Line,CB_ADDSTRING,0,LPARAM(dayText(i).c_str()));
        }
        populate();
        ShowWindow(win,SW_RESTORE); SetForegroundWindow(win); SetFocus(child(Song));
        return true;
    }
    void hide() { stop(); if (win) ShowWindow(win,SW_HIDE); }
    void close() {
        stop();
        if (win) DestroyWindow(win);
        win=nullptr;
        for (auto font : {normal,bold,large,title}) if (font) DeleteObject(font);
        if (landscape) DeleteObject(landscape);
    }
};
}
