#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace snow {
inline float clamp(float x) { return std::max(0.f,std::min(1.f,x)); }
inline float fade(float t) { t = clamp(t); return t*t*(3-2*t); }
inline float lineDistance(float x,float y,float a,float b,float c,float d) {
    float dx=c-a, dy=d-b, f=clamp(((x-a)*dx+(y-b)*dy)/(dx*dx+dy*dy));
    return std::hypot(x-a-f*dx,y-b-f*dy);
}

struct Sprite {
    int radius = 0;
    std::vector<uint8_t> alpha;
    void draw(int r, int type, float rotate) {
        radius = r;
        alpha.resize((r*2+1)*(r*2+1));
        constexpr float turn = 1.04719755f;
        int k = 0;
        for (int j=-r; j<=r; ++j) for (int i=-r; i<=r; ++i) {
            float length = std::hypot(float(i),float(j));
            float q = length/r, opacity;
            if (type <= 2) {
                opacity = std::exp(-(type==0 ? 2.8f : 5.3f)*q*q)*fade((1-q)*4);
            } else {
                float a = std::abs(std::remainder(std::atan2(float(j),float(i))+rotate,turn));
                float x = length*std::cos(a), y = length*std::sin(a);
                float dist = std::min(lineDistance(x,y,0,0,r*.84f,0),
                                      lineDistance(x,y,r*.44f,0,r*.66f,r*.22f));
                if (type == 4) {
                    dist = std::min(dist,lineDistance(x,y,r*.23f,0,r*.34f,r*.12f));
                    dist = std::min(dist,lineDistance(x,y,r*.18f,0,r*.14f,r*.081f));
                }
                opacity = clamp(.95f+.026f*r-dist) + .21f*std::exp(-3*q*q);
            }
            alpha[k++] = uint8_t(255*clamp(opacity));
        }
    }
};

struct Field {
    struct Flake {
        float x, y, speed, sway, phase, spin, light;
        int type, lastX, lastY;
    };
    Sprite sprites[5][12];
    std::vector<Flake> flakes;
    int width, height;
    float scale;
    uint32_t seed;
    float random() { seed = seed*1664525u+1013904223u; return (seed>>8)/16777216.f; }
    void reset(int w,int h,int intensity,uint32_t initial) {
        width=w; height=h; seed=initial;
        scale=std::clamp(std::min(w,h)/1080.f,.75f,2.f);
        static const int sizes[] = {2,4,7,9,14};
        for (int i=0; i<5; ++i) for (int a=0; a<(i<3?1:12); ++a)
            sprites[i][a].draw(int(sizes[i]*scale+.5f),i,a*1.04719755f/12);
        int n = std::clamp(int(w*double(h)/(scale*scale) * (intensity==0?52:intensity==1?112:212) / 1e6),30,1000);
        flakes.clear();
        for (int i=0; i<n; ++i) {
            float t = random();
            int type = t<.36f ? 0 : t<.62f ? 1 : t<.76f ? 2 : t<.93f ? 3 : 4;
            flakes.push_back({random()*(width+160*scale)-80*scale, random()*(height+64)-32,
                (28+type*18+random()*25)*scale, (13+random()*28)*scale, random()*6.28318f,
                (.16f+random()*.42f) * (random()<.5f?-1.f:1.f), .48f+random()*.50f,type,-100,-100});
        }
    }
    void render(uint32_t* pixels,float time) {
        // Only erase previously painted rectangles, including at the edges.
        for (const auto& f : flakes) {
            int r=sprites[f.type][0].radius;
            int x0=std::max(0,f.lastX-r), x1=std::min(width,f.lastX+r+1);
            if (x1<=x0) continue;
            for (int y=std::max(0,f.lastY-r); y<std::min(height,f.lastY+r+1); ++y)
                std::fill(pixels+y*width+x0,pixels+y*width+x1,0u);
        }
        float gust=scale*22*std::sin(time*.41f);
        for (auto& f : flakes) {
            float wave=f.phase+time*(.8f+f.spin*.34f);
            int x=int(f.x+f.sway*std::sin(wave)+gust);
            int y=int(std::fmod(f.y+32+time*f.speed,height+64.f)-32);
            f.lastX=x; f.lastY=y;
            int turn=f.type<3 ? 0 : int(std::abs(f.phase+f.spin*time)*11.45916f)%12;
            const auto& pic=sprites[f.type][turn];
            int r=pic.radius;
            if (x+r<0 || y+r<0 || x-r>=width || y-r>=height) continue;
            int gain=int(255*f.light*(.91f+.08f*std::cos(wave*1.7f)));
            for (int j=std::max(0,y-r);j<std::min(height,y+r+1);++j) {
                int row=(j-y+r)*(r*2+1);
                for (int i=std::max(0,x-r);i<std::min(width,x+r+1);++i) {
                    uint32_t a=(pic.alpha[row+i-x+r]*gain+127)/255;
                    // Premultiplied BGRA, with a slight icy tint.
                    uint32_t& dst=pixels[j*width+i];
                    if (a>(dst>>24)) dst=(a<<24)|((a*233/255)<<16)|((a*247/255)<<8)|a;
                }
            }
        }
    }
};
}
