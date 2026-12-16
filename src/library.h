#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include "rotation.h"
#include "voice.h"
#include "music.h"

namespace snow {
inline bool openGreeting(Speech& line,int day) {
    auto res=FindResourceW(nullptr,MAKEINTRESOURCEW(201),RT_RCDATA);
    auto data=res?LoadResource(nullptr,res):nullptr;
    return data && line.open(static_cast<const uint8_t*>(LockResource(data)),SizeofResource(nullptr,res),day);
}

struct Library {
    enum Source { Songs, Holiday, Scores };
    int source=Songs;
    std::vector<std::wstring> files;
    HolidayTracks pins;
    int count() const { return files.empty() ? 31 : int(files.size()); }
    std::wstring name(int n) const {
        if (files.empty()) return std::to_wstring(n+1)+L" декабря  ·  "+std::to_wstring(playlist[n].bpm)+L" BPM";
        auto s=files[n].substr(files[n].find_last_of(L'\\')+1);
        return s.substr(0,s.size()-4);
    }
    void scan(const std::wstring& folder) {
        WIN32_FIND_DATAW entry{};
        HANDLE it=FindFirstFileW((folder+L"\\*.mp3").c_str(),&entry);
        if (it==INVALID_HANDLE_VALUE) return;
        do {
            if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                files.push_back(folder+L"\\"+entry.cFileName);
        } while (FindNextFileW(it,&entry));
        FindClose(it);
        std::sort(files.begin(),files.end());
    }
    void load(const std::wstring& folder,int requested=Songs) {
        files.clear();
        pins={};
        if (requested==Songs) scan(folder);
        source=Songs;
#ifdef SNOWDAY_PERSONAL
        if (files.empty() && requested!=Scores) {
            source=Holiday;
            scan(folder.substr(0,folder.find_last_of(L'\\'))+L"\\Holiday");
        }
#endif
        for (int i=0;i<int(files.size());++i) {
            char utf8[1024]{};
            const auto& file=files[i];
            if (WideCharToMultiByte(CP_UTF8,0,file.c_str()+file.find_last_of(L'\\')+1,-1,utf8,sizeof(utf8),nullptr,nullptr))
                pins.identify(i,utf8);
        }
        if (files.empty()) source=Scores;
    }
    int today(Date date) const {
        return dailyTrack(date,count(),pins);
    }
};
}
