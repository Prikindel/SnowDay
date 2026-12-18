#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "melt.h"

namespace snow {
inline float clamp(float x) { return std::max(0.f,std::min(1.f,x)); }
inline float fade(float t) { t = clamp(t); return t*t*(3-2*t); }
inline float lineDistance(float x,float y,float a,float b,float c,float d) {
    float dx=c-a, dy=d-b, f=clamp(((x-a)*dx+(y-b)*dy)/(dx*dx+dy*dy));
    return std::hypot(x-a-f*dx,y-b-f*dy);
}

// Bake the white crystal and its soft blue rim into one premultiplied BGRA
// bitmap. The rim shows up on light surfaces without sampling the desktop.
inline void drawSprite(uint32_t* pixels, int r, int type, float rotate, int density=1) {
    constexpr float turn = 1.04719755f;
    const int side = (2*r+1)*density;
    for (int j=0; j<side; ++j) for (int i=0; i<side; ++i) {
        float u = (i+.5f)/density - (r+.5f), v = (j+.5f)/density - (r+.5f);
        float length = std::hypot(u,v);
        float q = length/r, ice, rim;
        if (type <= 2) {
            // Blend in a soft blue tint so distant flakes stay round on white.
            ice = .74f*std::exp(-(type==0 ? 2.8f : 5.3f)*q*q)*fade((1-q)*4);
            rim = .36f*fade((1-q)*1.45f)*(1-.4f*ice);
        } else {
            float a = std::abs(std::remainder(std::atan2(v,u)+rotate,turn));
            float x = length*std::cos(a), y = length*std::sin(a);
            float dist = std::min(lineDistance(x,y,0,0,r*.84f,0),
                                  lineDistance(x,y,r*.44f,0,r*.66f,r*.22f));
            if (type == 4) {
                dist = std::min(dist,lineDistance(x,y,r*.23f,0,r*.34f,r*.12f));
                dist = std::min(dist,lineDistance(x,y,r*.18f,0,r*.14f,r*.081f));
            }
            float edge = dist - (.45f+.026f*r);
            ice = clamp(clamp(.5f-edge*density) + .13f*std::exp(-3*q*q)*fade((1-q)*4));
            rim = .72f*fade(.5f+(.65f+.024f*r-edge)*density*.72f)*fade((1-q)*r)*(1-ice);
        }
        auto channel = [=](int white, int blue) { return uint32_t(white*ice+blue*rim+.5f); };
        *pixels++ = (channel(255,255)<<24) | (channel(239,32)<<16) |
                    (channel(249,84)<<8) | channel(255,132);
    }
}

struct Snowfall {
    struct Flake {
        float x, y, speed, sway, phase, spin, light;
        int type, lastX, lastY;
    };
    std::vector<Flake> flakes;
    int width, height;
    float scale;
    uint32_t seed;
    float random() { seed = seed*1664525u+1013904223u; return (seed>>8)/16777216.f; }
    int radius(int type) const {
        constexpr int sizes[] = {2,4,7,9,14};
        return int(sizes[type]*scale+.5f);
    }
    void reset(int w,int h,int intensity,uint32_t initial) {
        width=w; height=h; seed=initial;
        scale=std::clamp(std::min(w,h)/1080.f,.75f,2.f);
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
};

// Windows draws cached orientations on the CPU. macOS only needs one
// bitmap per type since Core Animation rotates the layers.
struct Field : Snowfall {
    std::vector<uint32_t> sprites[5][12];
    // All contacts on a monitor share the same small texture sequence.
    // Allocate it only on first use and cache individual thaw frames.
    MeltTrack tracks[meltLimit];
    std::vector<uint32_t> ice[meltSteps+1];
    void contact(uint32_t* pixels,Flake& f,int slot,double elapsed) {
        auto& track=tracks[slot];
        if (track.keys.empty()) track.reset(width,height,scale,seed,slot);
        MeltKey pose=track.sample(elapsed);
        int r=meltRadius(scale), side=2*r+1;
        f.lastX=int(pose.x);
        f.lastY=int(pose.y);
        if (pose.alpha<=0) return;
        if (ice[0].empty()) {
            ice[0].resize(side*side);
            drawSprite(ice[0].data(),r,4,0);
        }
        auto& pic=ice[pose.frame];
        if (pic.empty()) {
            pic=ice[0];
            thawSprite(pic.data(),r,1,pose.frame);
        }
        float c=std::cos(pose.angle)/pose.size, s=std::sin(pose.angle)/pose.size;
        int pad=int(r*pose.size)+2;
        for (int j=std::max(0,f.lastY-pad);j<=std::min(height-1,f.lastY+pad);++j) {
            for (int i=std::max(0,f.lastX-pad);i<=std::min(width-1,f.lastX+pad);++i) {
                float dx=i-pose.x, dy=j-pose.y;
                float u=r+c*dx+s*dy, v=r-s*dx+c*dy;
                if (u<0 || v<0 || u>=side-1 || v>=side-1) continue;
                const uint32_t* p=pic.data()+int(v)*side+int(u);
                if (!(p[0]|p[1]|p[side]|p[side+1])) continue;
                float a=u-int(u), b=v-int(v);
                auto channel=[&](int bit) {
                    auto line=[&](const uint32_t* row) {
                        return ((row[0]>>bit)&255)*(1-a)+((row[1]>>bit)&255)*a;
                    };
                    return uint32_t((line(p)*(1-b)+line(p+side)*b)*pose.alpha+.5f);
                };
                uint32_t alpha=channel(24);
                uint32_t& dst=pixels[j*width+i];
                if (alpha>(dst>>24)) dst=(alpha<<24)|(channel(16)<<16)|(channel(8)<<8)|channel(0);
            }
        }
    }

    void reset(int w,int h,int intensity,uint32_t initial) {
        Snowfall::reset(w,h,intensity,initial);
        for (auto& track:tracks) track.keys.clear();
        for (auto& pic:ice) pic.clear();
        for (int i=0; i<5; ++i) for (int a=0; a<(i<3?1:12); ++a) {
            int r = radius(i);
            sprites[i][a].resize((r*2+1)*(r*2+1));
            drawSprite(sprites[i][a].data(),r,i,a*1.04719755f/12);
        }
    }
    void render(uint32_t* pixels,float time,bool melting=true) {
        // Only erase previously painted rectangles, including at the edges.
        for (int i=0;i<int(flakes.size());++i) {
            const auto& f=flakes[i];
            // Clear the larger footprint even on the first frame after disabling.
            int r=meltSlot(i)>=0 ? meltRadius(scale)+2 : radius(f.type);
            int x0=std::max(0,f.lastX-r), x1=std::min(width,f.lastX+r+1);
            if (x1<=x0) continue;
            for (int y=std::max(0,f.lastY-r); y<std::min(height,f.lastY+r+1); ++y)
                std::fill(pixels+y*width+x0,pixels+y*width+x1,0u);
        }
        float gust=scale*22*std::sin(time*.41f);
        for (int index=0;index<int(flakes.size());++index) {
            auto& f=flakes[index];
            int slot=meltSlot(index);
            if (melting && slot>=0) {
                contact(pixels,f,slot,time);
                continue;
            }
            float wave=f.phase+time*(.8f+f.spin*.34f);
            int x=int(f.x+f.sway*std::sin(wave)+gust);
            int y=int(std::fmod(f.y+32+time*f.speed,height+64.f)-32);
            f.lastX=x; f.lastY=y;
            int turn=f.type<3 ? 0 : int(std::abs(f.phase+f.spin*time)*11.45916f)%12;
            const auto& pic=sprites[f.type][turn];
            int r=radius(f.type);
            if (x+r<0 || y+r<0 || x-r>=width || y-r>=height) continue;
            int gain=int(255*f.light*(.91f+.08f*std::cos(wave*1.7f)));
            for (int j=std::max(0,y-r);j<std::min(height,y+r+1);++j) {
                int row=(j-y+r)*(r*2+1);
                for (int i=std::max(0,x-r);i<std::min(width,x+r+1);++i) {
                    uint32_t p=pic[row+i-x+r];
                    if (!p) continue;
                    auto dim = [gain](uint32_t c) { return ((c&255)*gain+127)/255; };
                    uint32_t a=dim(p>>24);
                    uint32_t& dst=pixels[j*width+i];
                    if (a>(dst>>24)) dst=(a<<24)|(dim(p>>16)<<16)|(dim(p>>8)<<8)|dim(p);
                }
            }
        }
    }
};
}
