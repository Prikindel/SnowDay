#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <string>
#include <vector>
#include "mixer.h"
#include "library.h"
#include "mp3.h"

namespace snow {
class Player {
    struct Buffer { WAVEHDR header{}; int16_t samples[735]{}; };
    Buffer buffers[4];
    HWAVEOUT device = nullptr;
    size_t fileIndex = 0;
    int lastVolume = -1;
    Mp3Stream stream;
    void closeFile() {
        stream.close();
        mix.external = false;
        lastVolume = -1;
    }
    void selectFile() {
        closeFile();
        if (library.files.empty()) return;
        auto& path=library.files[fileIndex];
        mix.external=stream.open(path,true,0.f);
        updateVolume();
    }
    void submit(Buffer& b) {
        for (auto& sample:b.samples) sample=mix.next();
        waveOutWrite(device,&b.header,sizeof(WAVEHDR));
    }
public:
    Mixer mix;
    Library library;
    bool start(HWND owner,const Date& today,int track,int day) {
        mix.music.track=library.files.empty() ? track : today.song(31);
        openGreeting(mix.voice,day);
        fileIndex=track;
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
        if (waveOutOpen(&device,WAVE_MAPPER,&fmt,reinterpret_cast<DWORD_PTR>(owner),0,CALLBACK_WINDOW)!=MMSYSERR_NOERROR) {
            device=nullptr;
            return false;
        }
        if (!library.files.empty()) {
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
            stream.volume(n*.001f);
            lastVolume=n;
        }
    }
    void music(bool enabled) {
        mix.playMusic=enabled;
        if (!enabled) closeFile();
        else if (device && !library.files.empty()) selectFile();
    }
    void skip() {
        int n=(mix.music.track+1)%31;
        mix.music=Music{};
        mix.music.track=n;
        if (!library.files.empty()) fileIndex=(fileIndex+1)%library.files.size();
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
        mix=Mixer{};
    }
};
}
