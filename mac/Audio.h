#pragma once
#import <Foundation/Foundation.h>
#include "../src/mixer.h"
#include <cstring>
#include <iterator>

namespace snow {
constexpr int tracks = int(std::size(playlist));
constexpr int greetings = 366;
constexpr int duration = 60;

// AVAudioPlayer accepts a WAV buffer. Keep only the current selection in memory.
inline NSData *audio(NSData *bank, int track, int day, bool music, bool speech, bool previewVoice = false) {
    if ((!music && !speech) || track < 0 || track >= tracks) return nil;
    Mixer mix;
    if (speech && !mix.voice.open(static_cast<const uint8_t *>(bank.bytes), bank.length, day)) return nil;
    mix.music.track = track;
    mix.playMusic = music;
    mix.playSpeech = speech;
    mix.volume = 100; // The player handles the user's volume, including live adjustments.
    mix.end = rate * duration;
    const uint32_t samples = previewVoice ? uint32_t(mix.voice.frames) : uint32_t(mix.end);
    const uint32_t bytes = samples * 2;
    NSMutableData *wave = [NSMutableData dataWithLength:44 + bytes];
    auto *p = static_cast<uint8_t *>(wave.mutableBytes);
    std::memcpy(p, "RIFF\0\0\0\0WAVEfmt \x10\0\0\0\x01\0\x01\0", 24);
    auto put = [p](size_t offset, uint32_t value) { std::memcpy(p + offset, &value, 4); };
    put(4, bytes + 36);
    put(24, rate);
    put(28, rate * 2);
    put(32, (16 << 16) | 2);
    std::memcpy(p + 36, "data", 4);
    put(40, bytes);
    auto *pcm = reinterpret_cast<int16_t *>(p + 44);
    for (uint32_t i = 0; i < samples; ++i)
        pcm[i] = previewVoice ? int16_t(mix.voice.next() * .90f) : mix.next();
    return wave;
}
}
