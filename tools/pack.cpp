#include "../src/voice.h"
#include <cstdio>
#include <cstdlib>
#include <vector>

static int encode(snow::Adpcm& state, int val) {
    int delta = val - state.sample;
    int code = delta < 0 ? 8 : 0;
    delta = std::abs(delta);
    int step = state.steps[state.index];
    for (int bit = 4; bit; bit >>= 1, step >>= 1)
        if (delta >= step) { code |= bit; delta -= step; }
    state.decode(code);
    return code;
}

int main(int argc, char** argv) {
    if (argc != 3) return 1;
    std::vector<uint8_t> data(367*4);
    for (int day = 0; day <= 366; ++day) {
        for (int j=0; j<4; ++j) data[4*day + j] = uint8_t(data.size() >> (8*j));
        if (day == 366) break;
        char path[2048];
        std::snprintf(path,sizeof(path),"%s/%03d.wav",argv[1],day);
        FILE* file = std::fopen(path,"rb");
        if (!file) { std::fprintf(stderr,"Missing %s\n",path); return 2; }
        uint8_t header[44];
        if (std::fread(header,1,44,file) != 44 || snow::Speech::offset(header+24) != 22050 ||
            header[22] != 1 || header[34] != 16 || header[36] != 'd') return 3;
        snow::Adpcm state;
        int16_t pair[2];
        while (std::fread(pair,2,2,file) == 2) {
            int lo = encode(state,pair[0]);
            data.push_back(uint8_t(lo | (encode(state,pair[1]) << 4)));
        }
        std::fclose(file);
    }
    FILE* out = std::fopen(argv[2],"wb");
    if (!out || std::fwrite(data.data(),1,data.size(),out) != data.size()) return 4;
    return std::fclose(out);
}
