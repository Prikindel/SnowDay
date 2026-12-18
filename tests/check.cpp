#include "../src/arrival.h"
#include "../src/mixer.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <fstream>
#include <set>
#include <string>
#include <vector>
#include <iterator>

using namespace snow;

static void checkArrivals() {
    using Action=Arrival::Action;
    using Desktop=Arrival::Desktop;
    Arrival a;
    Date d{2026,12,30}, eve{2026,12,31}, jan{2027,1,1};
    assert(!a.arm({2026,11,30},0,0,0));
    assert(a.check(d,0,0,10000,Desktop::ready)==Action::stop); // waking is not an arrival
    assert(a.arm(d,0,0,10000));
    assert(a.check(d,0,0,12000,Desktop::locked)==Action::stop); // automatic Windows sign-in
    assert(a.check(d,0,0,13000,Desktop::ready)==Action::stop);
    assert(a.arm(d,0,0,14000));
    a.cancel(); // suspended or relocked before the timer fired
    assert(a.check(d,0,0,16000,Desktop::ready)==Action::stop);
    assert(a.arm(d,0,0,17000));
    assert(a.arm(d,0,0,18000)); // duplicate notification resets the same timer
    assert(a.check(d,0,0,19999,Desktop::ready)==Action::retry);
    assert(a.check(d,0,0,20000,Desktop::unavailable)==Action::retry);
    assert(a.check(d,0,0,20500,Desktop::ready)==Action::play);
    assert(a.check(d,0,0,20501,Desktop::ready)==Action::stop);
    assert(!a.arm(d,d.key(),0,21000));
    assert(!a.arm(d,0,d.key(),22000));
    assert(a.arm(eve,d.key(),0,23000));
    assert(a.check(eve,d.key(),eve.key(),25000,Desktop::ready)==Action::stop);
    assert(a.arm(eve,d.key(),0,26000));
    assert(a.check(eve,eve.key(),0,28000,Desktop::ready)==Action::stop);
    assert(a.arm(eve,d.key(),0,29000));
    assert(a.check(eve,d.key(),0,70000,Desktop::ready)==Action::stop);
    assert(a.arm(eve,d.key(),0,71000));
    assert(a.check(jan,d.key(),0,73000,Desktop::ready)==Action::stop); // midnight
    assert(a.arm(jan,eve.key(),0,74000));
    assert(a.check(jan,eve.key(),0,76000,Desktop::ready)==Action::play);
    assert(!a.arm({2027,1,2},jan.key(),0,77000));
    std::puts("Daily login and unlock, locked desktop, sleep, skip, midnight and duplicate events OK");
}

static void checkSnowContrast() {
    Snowfall field;
    for (int h : {720,1080,2160}) {
        field.reset(h*16/9,h,1,42);
        for (int type=0; type<5; ++type) for (int density : {1,2}) {
            int r=field.radius(type), side=(2*r+1)*density;
            std::vector<uint32_t> pixels(side*side);
            for (int angle=0; angle<(type<3 ? 1 : 12); ++angle) {
                drawSprite(pixels.data(),r,type,angle*1.04719755f/12,density);
                int bright=0, shaded=0;
                for (uint32_t p : pixels) {
                    int a=p>>24, red=(p>>16)&255, green=(p>>8)&255, blue=p&255;
                    assert(red<=a && green<=a && blue<=a);
                    // Premultiplied luma is the change on black. A minus luma
                    // is the change on white, before per-flake opacity.
                    int luma=(54*red+183*green+19*blue)/256;
                    bright += luma>=155;
                    shaded += a-luma >= (type<3 ? 35 : 70);
                }
                assert(!pixels.front() && !pixels.back());
                assert(bright>0 && shaded>=density*density*4);
            }
        }
    }
    std::puts("Snow contrast on white and black, all sizes and rotations at 1x and 2x OK");
}

static void checkMelting() {
    int count=0;
    for (int i=0;i<1000;++i) {
        if (meltSlot(i)>=0) assert(meltSlot(i)==count++);
        assert(count<=5);
    }
    assert(count==5);
    for (int slot=0;slot<count;slot++) {
        MeltTrack track;
        track.reset(1920,1080,1,123,slot);
        int holds=0;
        for (size_t i=1;i<track.keys.size();++i) {
            const auto& a=track.keys[i-1];
            const auto& b=track.keys[i];
            assert(b.time>a.time && b.alpha>=0 && b.alpha<=1 && b.size>0 && b.size<=1);
            // Identify contact by the first receding arm, independently of timing.
            if (i+1<track.keys.size() && b.frame==0 && track.keys[i+1].frame==1) {
                ++holds;
                assert(b.time-a.time>=.499f && b.time-a.time<=1.001f);
                assert(a.x==b.x && a.y==b.y && a.angle==b.angle && a.size==b.size);
                assert(!a.frame && a.alpha>.8f && a.y>0 && a.y<1080);
                auto bead=std::find_if(track.keys.begin()+i,track.keys.end(),
                                       [](const MeltKey& k){ return k.frame==meltSteps; });
                assert(bead!=track.keys.end() && bead->y==b.y);
                auto end=std::find_if(bead,track.keys.end(),[](const MeltKey& k){ return k.alpha==0; });
                assert(end!=track.keys.end() && end->frame==meltSteps);
                assert(end->time-bead->time>=3.999f && end->time-bead->time<=5.001f);
                assert(end->y-bead->y>=25.99f && end->y-bead->y<=45.01f);
                for (auto k=bead;k!=end;++k)
                    assert(k->y<(k+1)->y && k->alpha>=(k+1)->alpha);
                auto middle=track.sample((a.time+b.time)*.5-track.offset);
                assert(middle.x==a.x && middle.y==a.y && middle.frame==0);
                auto sliding=track.sample((bead->time+end->time)*.5-track.offset);
                assert(sliding.y>bead->y && sliding.y<end->y && sliding.alpha==bead->alpha);
            }
        }
        assert(holds>1 && track.keys.back().alpha==0);
    }
    for (int density:{1,2}) {
        int r=meltRadius(1), side=(2*r+1)*density;
        std::vector<uint32_t> sprite(side*side);
        drawSprite(sprite.data(),r,4,0,density);
        int extent=side;
        for (int step=0;step<=meltSteps;++step) {
            auto frame=sprite;
            thawSprite(frame.data(),r,density,step);
            int edge=0;
            for (int i=0;i<int(frame.size());++i) {
                uint32_t p=frame[i];
                if (!p) continue;
                assert((p&255)<=(p>>24) && ((p>>8)&255)<=(p>>24) && ((p>>16)&255)<=(p>>24));
                edge=std::max(edge,std::abs(i%side-side/2));
            }
            if (!step) assert(edge>r*density*.7);
            if (step==meltSteps) assert(edge>0 && edge<=r*density*.35);
            assert(edge<=extent+1);
            extent=edge;
        }
    }
    for (int density:{0,1,2}) {
        Field field, plain;
        constexpr int w=800,h=500;
        field.reset(w,h,density,77);
        plain.reset(w,h,density,77);
        std::vector<uint32_t> pixels(w*h), reference(w*h);
        for (float time:{0.f,2.7f,4.f,5.1f,6.8f,15.f,200.f,86400.f}) {
            field.render(pixels.data(),time,true);
            plain.render(reference.data(),time,false);
            if (time==2.7f) assert(pixels!=reference);
            field.render(pixels.data(),time,false);
            assert(pixels==reference); // No pixels left behind when the switch is cleared.
        }
    }
    std::puts("Melt: hold, ice to droplet, opacity, density cap and clean toggle OK");
}

int main(int argc,char** argv) {
    Date jan{2027,1,1}, dec{2026,12,16};
    assert(jan.daysLeft()==0 && jan.newYear() && jan.shouldGreet(0,0));
    assert(!jan.shouldGreet(jan.key(),0) && !jan.shouldGreet(0,jan.key()));
    assert(dec.daysLeft()==16 && dec.song(31)==15 && jan.song(31)==0);
    assert((Date{2028,1,2}.daysLeft()==365));
    assert((Date{2100,1,2}.daysLeft()==364));
    assert((Date{2000,2,29}.daysLeft()==307));
    for (int d=1;d<=31;++d) {
        Date date{2026,12,d};
        assert(date.daysLeft()==32-d && date.song(31)==d-1);
        assert(date.shouldGreet(0,0) && !date.shouldGreet(date.key(),0));
        date.month=10;
        assert(!date.shouldGreet(0,0));
        for (int size=1;size<=40;++size) assert(date.song(size)>=0 && date.song(size)<size);
    }
    assert(!std::wcscmp(unit(21),L"день") && !std::wcscmp(unit(11),L"дней"));
    assert(!std::wcscmp(unit(14),L"дней") && !std::wcscmp(unit(3),L"дня"));
    std::ifstream file("assets/voice.bin",std::ios::binary);
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)),{});
    Speech speech;
    assert(!speech.open(data.data(),8,0) && !speech.open(data.data(),data.size(),366));
    size_t shortest=SIZE_MAX, longest=0;
    for (int i=0;i<366;++i) {
        assert(speech.open(data.data(),data.size(),i));
        assert(speech.frames>rate && speech.frames<rate*10);
        shortest=std::min(shortest,speech.frames);
        longest=std::max(longest,speech.frames);
        double energy=0;
        for (size_t j=0;j<speech.frames;++j) {
            double value=speech.next()/32768.;
            energy+=value*value;
        }
        assert(energy/speech.frames>.00025 && speech.next()==0);
    }
    std::printf("366 greeting clips, %.2f to %.2f s\n",double(shortest)/rate,double(longest)/rate);
    std::set<std::string> tunes;
    for (int i=0;i<31;++i) {
        const auto& t=playlist[i];
        assert(strlen(t.line)==64 && strlen(t.chords)==8);
        assert(tunes.insert(t.line).second);
        for (const char* c=t.line; *c; ++c) assert(*c=='.' || (*c>='1' && *c<='9'));
        Music m;
        m.track=i;
        float peak=0;
        for (int j=0;j<rate*4;++j) peak=std::max(peak,std::abs(m.next()));
        assert(peak>.1 && peak<1.2f);
    }
    std::puts("31 distinct scores, calendar, leap years, auto-start limits OK");
    checkArrivals();
    checkSnowContrast();
    checkMelting();
    for (int intensity=0;intensity<3;++intensity) {
        Field field;
        for (auto size: {std::pair<int,int>{160,90},{1920,1080},{3840,2160}}) {
            int w=size.first,h=size.second;
            std::vector<uint32_t> pixels(w*h);
            field.reset(w,h,intensity,42);
            for (int frame=0;frame<65;++frame) field.render(pixels.data(),frame*.38f);
            int visible=0;
            for (uint32_t p:pixels) {
                if (p) ++visible;
                unsigned alpha=p>>24;
                assert((p&255)<=alpha && ((p>>8)&255)<=alpha && ((p>>16)&255)<=alpha);
            }
            assert(visible>5 && visible<w*h/2);
        }
    }
    std::puts("3 snow densities at 160x90, Full HD and 4K OK");
    Mixer mix;
    assert(mix.voice.open(data.data(),data.size(),16));
    mix.music.track=15; mix.end=12*rate;
    std::ofstream out;
    if (argc>1) out.open(argv[1],std::ios::binary);
    int peak=0;
    for (int i=0;i<=mix.end;++i) {
        if (i==rate*3) assert(mix.duck()<.21f);
        if (i==rate*9) assert(mix.duck()==1.f);
        int16_t sample=mix.next();
        if (i==0 || i==mix.end) assert(sample==0);
        peak=std::max(peak,std::abs(int(sample)));
        if (out.is_open()) out.write(reinterpret_cast<char*>(&sample),sizeof(sample));
    }
    assert(peak>3000 && peak<32767);
    mix.restartVoice();
    assert(mix.voice.pos==0 && mix.voiceStart>mix.frame);
    std::printf("Mix, ducking, fades, replay OK. Peak %d\n",peak);
}
