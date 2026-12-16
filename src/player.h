#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <string>
#include <vector>
#include "mixer.h"
#include "calendar.h"

namespace snow {
class Player {
    struct Buffer { WAVEHDR header{}; int16_t samples[735]{}; };
    Buffer buffers[4];
    HWAVEOUT device = nullptr;
    std::vector<std::wstring> files;
    size_t fileIndex = 0;
    int lastVolume = -1;
    static bool media(const std::wstring& cmd) {
        return mciSendStringW(cmd.c_str(),nullptr,0,nullptr)==0;
    }
    void closeFile() {
        if (mix.external) media(L"close SnowDayMP3");
        mix.external = false;
        lastVolume = -1;
    }
    void selectFile() {
        closeFile();
        if (files.empty()) return;
        auto& path=files[fileIndex];
        if (!media(L"open \""+path+L"\" type mpegvideo alias SnowDayMP3")) return;
        mix.external = true;
        if (!media(L"setaudio SnowDayMP3 volume to 0") || !media(L"play SnowDayMP3 repeat")) {
            closeFile(); // The built-in score is available even without an MP3 codec.
            return;
        }
        updateVolume();
    }
    void submit(Buffer& b) {
        for (auto& sample:b.samples) sample=mix.next();
        waveOutWrite(device,&b.header,sizeof(WAVEHDR));
    }
public:
    Mixer mix;
    bool start(HWND owner,const std::wstring& folder,const Date& today) {
        mix.music.track=today.song(31);
        HRSRC res=FindResourceW(nullptr,MAKEINTRESOURCEW(201),RT_RCDATA);
        if (res) {
            HGLOBAL data=LoadResource(nullptr,res);
            mix.voice.open(static_cast<const uint8_t*>(LockResource(data)),SizeofResource(nullptr,res),today.daysLeft());
        }
        WIN32_FIND_DATAW entry{};
        HANDLE it=FindFirstFileW((folder+L"\\*.mp3").c_str(),&entry);
        if (it!=INVALID_HANDLE_VALUE) {
            do {
                if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                    files.push_back(folder+L"\\"+entry.cFileName);
            } while (FindNextFileW(it,&entry));
            FindClose(it);
            std::sort(files.begin(),files.end());
        }
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
        if (waveOutOpen(&device,WAVE_MAPPER,&fmt,reinterpret_cast<DWORD_PTR>(owner),0,CALLBACK_WINDOW)!=MMSYSERR_NOERROR) {
            device=nullptr;
            return false;
        }
        if (!files.empty()) {
            fileIndex=today.song(int(files.size()));
            if (mix.playMusic) selectFile();
        }
        for (auto& b:buffers) {
            b.header.lpData=reinterpret_cast<LPSTR>(b.samples);
            b.header.dwBufferLength=sizeof(b.samples);
            if (waveOutPrepareHeader(device,&b.header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR) {
                stop();
                return false;
            }
            submit(b);
        }
        return true;
    }
    void done(WAVEHDR* h) {
        if (device) for (auto& b:buffers) if (h==&b.header && (b.header.dwFlags & WHDR_DONE)) submit(b);
    }
    void updateVolume() {
        if (!mix.external) return;
        int n=mix.playMusic ? int(700*mix.master()*mix.duck()) : 0;
        if (n != lastVolume) {
            media(L"setaudio SnowDayMP3 volume to "+std::to_wstring(n));
            lastVolume=n;
        }
    }
    void music(bool enabled) {
        mix.playMusic=enabled;
        if (!enabled) closeFile();
        else if (device && !files.empty()) selectFile();
    }
    void skip() {
        int n=(mix.music.track+1)%31;
        mix.music=Music{};
        mix.music.track=n;
        if (!files.empty()) fileIndex=(fileIndex+1)%files.size();
        music(true);
    }
    void stop() {
        closeFile();
        if (device) {
            waveOutReset(device);
            for (auto& b:buffers)
                if (b.header.dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(device,&b.header,sizeof(WAVEHDR));
            waveOutClose(device);
            device=nullptr;
        }
    }
};
}
