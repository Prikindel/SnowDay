#pragma once
// Windows playback with miniaudio 0.11.23, MIT-0; no DirectShow codecs needed.
#define MA_NO_ENCODING
#define MA_NO_FLAC
#define MA_NO_WAV
#define MA_NO_GENERATION
#define MA_NO_NULL
#define MA_NO_DSOUND
#include <miniaudio.h>
#include <memory>
#include <string>

namespace snow {
class Mp3Stream {
    struct State {
        ma_engine engine;
        ma_sound sound;
        bool ready=false, loaded=false;
        ~State() {
            if (loaded) ma_sound_uninit(&sound);
            if (ready) ma_engine_uninit(&engine);
        }
    };
    std::unique_ptr<State> active;
public:
    bool open(const std::wstring& path,bool loop,float volume) {
        close();
        auto data=std::make_unique<State>();
        if (ma_engine_init(nullptr,&data->engine)!=MA_SUCCESS) return false;
        data->ready=true;
        if (ma_sound_init_from_file_w(&data->engine,path.c_str(),MA_SOUND_FLAG_STREAM |
               MA_SOUND_FLAG_NO_SPATIALIZATION,nullptr,nullptr,&data->sound)!=MA_SUCCESS) return false;
        data->loaded=true;
        ma_sound_set_volume(&data->sound,volume);
        ma_sound_set_looping(&data->sound,loop);
        if (ma_sound_start(&data->sound)!=MA_SUCCESS) return false;
        active=std::move(data);
        return true;
    }
    void close() { active.reset(); }
    void volume(float gain) { if (active) ma_sound_set_volume(&active->sound,gain); }
    int length() const {
        float s=0;
        if (active) ma_sound_get_length_in_seconds(&active->sound,&s);
        return int(s*1000);
    }
    int position() const {
        float s=0;
        if (active) ma_sound_get_cursor_in_seconds(&active->sound,&s);
        return int(s*1000);
    }
    bool finished() const { return !active || ma_sound_at_end(&active->sound); }
    bool seek(int ms) {
        return active && ma_sound_seek_to_second(&active->sound,ms*.001f)==MA_SUCCESS;
    }
};
}
