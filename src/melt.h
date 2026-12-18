#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace snow {
// Replace a small, stable subset of ordinary flakes. A change in density
// preserves the indices and animation clocks of the surviving flakes.
constexpr int meltLimit=5, meltSteps=32;
constexpr int meltSlot(int index) {
    return index%40==19 && index/40<meltLimit ? index/40 : -1;
}
inline int meltRadius(float scale) { return int(21*scale+.5f); }
inline float ease(float x) {
    x=std::clamp(x,0.f,1.f);
    return x*x*(3-2*x);
}

struct MeltKey {
    float time, x, y, angle, size, alpha;
    int frame;
};

// Both renderers use the same timeline in seconds, measured from the top
// of the display. Only the small crystal texture changes during thawing.
struct MeltTrack {
    std::vector<MeltKey> keys;
    float offset=0;
    void reset(int width,int height,float scale,uint32_t seed,int slot) {
        seed^=0x9e3779b9u*uint32_t(slot+1);
        auto random=[&]() {
            seed=seed*1664525u+1013904223u;
            return (seed>>8)/16777216.f;
        };
        keys.clear();
        float start=0;
        // Independent, unequal loops prevent the contacts from synchronizing.
        for (int pass=0;pass<6;++pass) {
            float x=width*(.08f+.84f*random());
            float y=height*(.18f+.59f*random());
            float speed=(110+30*random())*scale;
            float top=-26*scale, brake=.84f;
            float flight=std::max(brake+.1f,(y-top)/speed+brake*.5f);
            float hold=.5f+.5f*random(), thaw=2.3f+.85f*random(), drip=4+random();
            float spin=(random()-.5f)*.7f, angle=(random()-.5f)*1.0f;
            float phase=random()*6.283185f, sway=(8+14*random())*scale;
            float size=.88f+.12f*random(), light=.82f+.15f*random();
            if (!pass) offset=std::max(0.f,flight-(1.9f+slot*1.65f+.6f*random()));
            // The final approach has continuous velocity at the start of
            // braking and zero velocity at contact. Freeze drift and spin too.
            auto approach=[&](float t) {
                float b=std::max(0.f,t-(flight-brake));
                float motion=t-b*b/(2*brake), remaining=motion-(flight-brake*.5f);
                float at=motion/(flight-brake*.5f);
                keys.push_back({start+t,x+sway*(std::sin(phase+remaining)-std::sin(phase)),
                    top+(y-top)*at,angle+spin*remaining,size*(.66f+.34f*ease(b/brake)),
                    light*ease(t/.25f),0});
            };
            int steps=int(std::ceil((flight-brake)*5));
            for (int i=0;i<steps;i++) approach((flight-brake)*i/steps);
            for (int i=0;i<8;i++) approach(flight-brake+brake*i/8);
            float hit=start+flight;
            keys.push_back({hit,x,y,angle,size,light,0});
            keys.push_back({hit+hold,x,y,angle,size,light,0});
            for (int i=1;i<=meltSteps;i++) {
                float u=float(i)/meltSteps;
                keys.push_back({hit+hold+thaw*u,x,y,angle,size,light,i});
            }
            // Let the bead gather speed, then run down the glass at a
            // nearly steady pace. Keep its highlight until the last part.
            float distance=std::min((6.5f+2.5f*random())*drip*scale,(height-y)*.8f);
            constexpr int dripSteps=24;
            for (int i=1;i<=dripSteps;i++) {
                float u=float(i)/dripSteps;
                float travel=u*u*(2-u);
                keys.push_back({hit+hold+thaw+drip*u,x,y+distance*travel,angle,
                                size*(1-.28f*u*u),light*(1-ease((u-.6f)/.4f)),meltSteps});
            }
            start=keys.back().time+.15f;
        }
    }
    MeltKey sample(double elapsed) const {
        float t=float(std::fmod(elapsed+offset,keys.back().time));
        auto next=std::upper_bound(keys.begin(),keys.end(),t,
                                  [](float time,const MeltKey& k){ return time<k.time; });
        if (next==keys.end()) return keys.back();
        const auto& a=*(next-1);
        const auto& b=*next;
        float u=(t-a.time)/(b.time-a.time);
        auto mix=[u](float x,float y){ return x+(y-x)*u; };
        return {t,mix(a.x,b.x),mix(a.y,b.y),mix(a.angle,b.angle),mix(a.size,b.size),
                mix(a.alpha,b.alpha),a.frame};
    }
};

// Erode the arms at slightly different rates. A small, translucent bead
// gathers at the centre, with a bright reflection and a cool lower rim.
// Input and output use premultiplied BGRA, including Retina displays.
inline void thawSprite(uint32_t* pixels,int radius,int density,int frame) {
    if (!frame) return;
    float u=float(frame)/meltSteps;
    float front=1.08f-1.24f*u;
    float water=ease((u-.45f)/.51f), drop=.1f+.145f*water;
    int side=(2*radius+1)*density;
    for (int j=0;j<side;++j) for (int i=0;i<side;++i) {
        uint32_t& p=pixels[j*side+i];
        float x=(i+.5f-side*.5f)/(radius*density), y=(j+.5f-side*.5f)/(radius*density);
        float q=std::sqrt(x*x+y*y);
        if (!p && q>.36f) continue;
        float edge=q+.045f*std::sin(x*12+y*9)+.035f*std::sin(y*17-x*6);
        float ice=ease((front-edge+.08f)/.16f)*(1-u*.22f);
        float a=0, glint=0;
        if (water>0 && q<.36f) {
            float dx=x/drop, dy=y/drop;
            float d=std::sqrt(dx*dx+dy*dy*.87f);
            float rim=ease((d-.48f)*2.1f);
            float spec=ease(1-((dx+.31f)*(dx+.31f)+(dy+.38f)*(dy+.38f))/.13f);
            glint=std::min(1.f,.22f+.7f*spec+.48f*rim*std::max(0.f,dy));
            a=water*ease((1.12f-d)*4.4f)*std::min(1.f,.21f+.53f*rim+.77f*spec);
        }
        auto channel=[&](int bit,float dark) {
            float c=dark+(255-dark)*glint;
            return uint32_t(((p>>bit)&255)*ice*(1-a)+c*a+.5f);
        };
        p=(channel(24,255)<<24)|(channel(16,26)<<16)|(channel(8,83)<<8)|channel(0,141);
    }
}
}
