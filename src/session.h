#pragma once
#include <windows.h>
#include <wtsapi32.h>
#include <cwchar>
#include "arrival.h"

namespace snow {
// A logon started by Windows before the PIN prompt can be WTSActive while
// still locked. Check both the session lock flag and the input desktop.
inline Arrival::Desktop desktopState() {
    using State=Arrival::Desktop;
    LPWSTR buffer=nullptr;
    DWORD size=0;
    if (!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE,WTS_CURRENT_SESSION,
                                     WTSSessionInfoEx,&buffer,&size)) return State::unavailable;
    const auto* info=reinterpret_cast<const WTSINFOEXW*>(buffer);
    State state=State::unavailable;
    if (info && size>=sizeof(WTSINFOEXW) && info->Level==1) {
        const auto& session=info->Data.WTSInfoExLevel1;
        if (session.SessionFlags==WTS_SESSIONSTATE_LOCK || session.SessionState==WTSDisconnected)
            state=State::locked;
        else if (session.SessionState==WTSActive && session.SessionFlags==WTS_SESSIONSTATE_UNLOCK)
            state=State::ready;
    }
    WTSFreeMemory(buffer);
    if (state!=State::ready) return state;
    HDESK desktop=OpenInputDesktop(0,FALSE,DESKTOP_READOBJECTS);
    if (!desktop) return State::unavailable;
    wchar_t name[128]{};
    bool visible=GetUserObjectInformationW(desktop,UOI_NAME,name,sizeof(name),&size) &&
                 _wcsicmp(name,L"Default")==0;
    CloseDesktop(desktop);
    return visible && GetShellWindow() ? State::ready : State::unavailable;
}
}
