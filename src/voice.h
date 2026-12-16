#pragma once
#include <cstdint>
#include <cstddef>

namespace snow {
// 4-bit IMA ADPCM, low nibble first. Each greeting starts from a zero state.
struct Adpcm {
    static constexpr int steps[89] = {
        7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,
        60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,
        307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,
        1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,
        4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,
        13899,15289,16818,18500,20350,22385,24623,27086,29794,32767
    };
    int sample = 0, index = 0;
    int decode(int code) {
        static constexpr int adjustment[] = {-1,-1,-1,-1,2,4,6,8};
        int step = steps[index], diff = step >> 3;
        if (code & 1) diff += step >> 2;
        if (code & 2) diff += step >> 1;
        if (code & 4) diff += step;
        sample += (code & 8) ? -diff : diff;
        sample = sample < -32768 ? -32768 : sample > 32767 ? 32767 : sample;
        index += adjustment[code & 7];
        index = index < 0 ? 0 : index > 88 ? 88 : index;
        return sample;
    }
};
struct Speech {
    Adpcm state;
    const uint8_t* bytes = nullptr;
    size_t pos = 0, frames = 0;
    static uint32_t offset(const uint8_t* p) {
        return p[0] | p[1]<<8 | p[2]<<16 | (uint32_t(p[3])<<24);
    }
    bool open(const uint8_t* data, size_t size, int day) {
        *this = {};
        if (!data || size < 367*4 || day < 0 || day > 365) return false;
        uint32_t a = offset(data + 4*day), b = offset(data + 4*day + 4);
        if (a < 367*4 || b <= a || b > size) return false;
        bytes = data + a;
        frames = (b-a)*2;
        return true;
    }
    int next() {
        if (pos >= frames) return 0;
        int code = bytes[pos/2] >> ((pos%2)*4);
        ++pos;
        return state.decode(code & 15);
    }
};
}
