#pragma once
#include "startup.h"
#include <algorithm>

namespace snow {
struct Settings : StartupShortcut {
    std::wstring ini;
    bool snowing=true, melting=true, music=true, voice=true, first=true;
    int seconds=60, intensity=1, volume=55, last=0, skipped=0;

    int read(const wchar_t* name,int fallback) const {
        return int(GetPrivateProfileIntW(L"SnowDay",name,fallback,ini.c_str()));
    }
    bool write(const wchar_t* key,int value) const {
        return WritePrivateProfileStringW(L"SnowDay",key,std::to_wstring(value).c_str(),ini.c_str())!=FALSE;
    }
    bool load() {
        wchar_t path[32768];
        DWORD n=GetModuleFileNameW(nullptr,path,32768);
        if (!n || n>=32768) return false;
        exe.assign(path,n);
        dir=exe.substr(0,exe.find_last_of(L'\\'));
        ini=dir+L"\\SnowDay.ini";
        if (SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_STARTUP,nullptr,SHGFP_TYPE_CURRENT,path)))
            link=std::wstring(path)+L"\\SnowDay.lnk";
        first=!read(L"Configured",0);
        snowing=read(L"Snow",1)!=0;
        melting=read(L"Melting",1)!=0;
        music=read(L"Music",1)!=0;
        voice=read(L"Voice",1)!=0;
        intensity=std::clamp(read(L"Intensity",1),0,2);
        seconds=read(L"Seconds",60);
        if (seconds!=15 && seconds!=30 && seconds!=60 && seconds!=180 && seconds!=0) seconds=60;
        volume=std::clamp(read(L"Volume",55),0,100);
        last=read(L"LastGreeting",0);
        skipped=read(L"Skip",0);
        return true;
    }
    bool save() const {
        return write(L"Snow",snowing) && write(L"Melting",melting) &&
            write(L"Music",music) && write(L"Voice",voice) &&
            write(L"Intensity",intensity) && write(L"Seconds",seconds) && write(L"Volume",volume) &&
            write(L"LastGreeting",last) && write(L"Skip",skipped) && write(L"Configured",1);
    }
};
}
