#pragma once
#include "player.h"

namespace snow {
// Full songs stream from disk. Only a selected voice clip or synthesized
// one-minute score needs a PCM buffer. Closing the panel frees both.
class Preview {
    HWAVEOUT device=nullptr;
    WAVEHDR header{};
    std::vector<int16_t> pcm, output;
    bool mp3=false;
    int offset=0;
    Mp3Stream song;
    void resetBuffer() {
        if (device && (header.dwFlags&WHDR_PREPARED)) {
            waveOutReset(device);
            waveOutUnprepareHeader(device,&header,sizeof(header));
            header={};
        }
    }
public:
    int length=0;
    void stop() {
        song.close();
        mp3=false;
        resetBuffer();
        if (device) waveOutClose(device);
        device=nullptr;
        std::vector<int16_t>().swap(pcm);
        std::vector<int16_t>().swap(output);
        offset=length=0;
    }
    int position() const {
        if (mp3) return song.position();
        if (!device) return 0;
        MMTIME t{};
        t.wType=TIME_SAMPLES;
        waveOutGetPosition(device,&t,sizeof(t));
        int ms=t.wType==TIME_SAMPLES ? int(1000LL*t.u.sample/rate) :
               t.wType==TIME_BYTES ? int(500LL*t.u.cb/rate) : int(t.u.ms);
        return std::min(length,offset+ms);
    }
    bool finished() const {
        if (!mp3) return !device || (header.dwFlags&WHDR_DONE);
        return song.finished();
    }
    bool seek(int ms,int volume) {
        if (length<1) return false;
        ms=std::clamp(ms,0,length-1);
        if (mp3) return song.seek(ms);
        resetBuffer();
        offset=ms;
        size_t first=size_t(ms)*rate/1000;
        output.resize(pcm.size()-first);
        for (size_t i=0;i<output.size();++i) output[i]=int16_t(pcm[first+i]*volume/100);
        header.lpData=reinterpret_cast<LPSTR>(output.data());
        header.dwBufferLength=DWORD(output.size()*2);
        return !waveOutPrepareHeader(device,&header,sizeof(header)) && !waveOutWrite(device,&header,sizeof(header));
    }
    bool adjust(int volume) {
        if (mp3) { song.volume(volume*.01f); return true; }
        return !device || seek(position(),volume);
    }
    bool play(const Library& lib,bool speech,int index,int volume) {
        stop();
        if (!speech && !lib.files.empty()) {
            mp3=song.open(lib.files[index],false,volume*.01f);
            length=song.length();
            return mp3;
        }
        Mixer mix;
        if (speech) {
            if (!openGreeting(mix.voice,index)) return false;
            pcm.resize(mix.voice.frames);
            for (auto& sample:pcm) sample=int16_t(mix.voice.next()*.90f);
        } else {
            mix.music.track=index;
            mix.playSpeech=false;
            mix.volume=100;
            pcm.resize(size_t(mix.end));
            for (auto& sample:pcm) sample=mix.next();
        }
        length=int(pcm.size()*1000/rate);
        WAVEFORMATEX format{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
        return !waveOutOpen(&device,WAVE_MAPPER,&format,0,0,CALLBACK_NULL) && seek(0,volume);
    }
};
}
