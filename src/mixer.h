#pragma once
#include "music.h"
#include "voice.h"
#include "snow.h"

namespace snow {
struct Mixer {
    Music music;
    Speech voice;
    bool playMusic=true, playSpeech=true, external=false;
    int volume=55;
    int64_t frame=0, voiceStart=rate*2, end=rate*60;
    void restartVoice() {
        voice.state = {};
        voice.pos = 0;
        voiceStart = frame + rate/3;
    }
    float master() const {
        return volume*.01f*fade(float(frame)/rate)*
            (end ? fade(float(end-frame)/(rate*1.9f)) : 1.f);
    }
    float duck() const {
        if (!playSpeech || !voice.frames) return 1.f;
        float elapsed = float(frame-voiceStart)/rate;
        return 1.f-.80f * fade((elapsed+.5f)*2) *
                           fade((float(voice.frames)/rate+.65f-elapsed)/.65f);
    }
    int16_t next() {
        float value=0;
        if (playMusic && !external) value += .82f*music.next()*duck();
        if (playSpeech && frame>=voiceStart && voice.pos<voice.frames)
            value += voice.next()*(.90f/32768.f);
        value *= master();
        ++frame;
        return int16_t(32767.f*std::clamp(value,-1.f,1.f));
    }
};
}
