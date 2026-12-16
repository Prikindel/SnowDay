#include "../src/rotation.h"
#include <cassert>
#include <cstdio>
#include <set>
using namespace snow;
int main() {
    HolidayTracks pins;
    pins.identify(13,u8"14 Новогодняя — Дискотека Авария.mp3");
    pins.identify(12,"13 Happy New Year — ABBA.mp3");
    pins.identify(3,u8"04 Новогодняя — Сергей Трофимов и «Диамант».mp3");
    assert(pins.eve==13 && pins.january==12);
    std::set<std::vector<int>> seasons;
    for (int year=2000;year<2200;++year) {
        std::vector<int> songs;
        for (int d=0;d<32;++d) {
            Date date=d==31?Date{year+1,1,1}:Date{year,12,d+1};
            int track=dailyTrack(date,14,pins);
            assert(track>=0 && track<14 && track==dailyTrack(date,14,pins));
            for (int i=std::max(0,d-6);i<d;++i) assert(songs[i]!=track);
            songs.push_back(track);
        }
        for (int start : {0,14,28}) {
            int length=std::min(14,32-start);
            assert(int(std::set<int>(songs.begin()+start,songs.begin()+start+length).size())==length);
        }
        assert(songs[30]==13 && songs[31]==12);
        assert(seasons.insert(songs).second);
        if (year==2026) { for (int i:songs) printf("%02d ",i+1); puts(""); }
    }
    for (int n=0;n<65;++n) for (auto fixed : {HolidayTracks{},HolidayTracks{0,-1},HolidayTracks{-1,1},HolidayTracks{n-1,n-2}}) {
        std::set<int> used;
        int previous=-1;
        for(int d=0;d<32;++d) {
            Date date=d==31?Date{2027,1,1}:Date{2026,12,d+1};
            int song=dailyTrack(date,n,fixed);
            assert(song>=0 && song<std::max(1,n));
            if(n<2) continue;
            if(d%n==0) used.clear();
            assert(used.insert(song).second && previous!=song);
            if(d==30 && fixed.eve>=0) assert(song==fixed.eve);
            if(d==31 && fixed.january>=0) assert(song==fixed.january);
            previous=song;
        }
    }
    puts("200 seasons, both holidays, repeat boundaries, missing files and 0–64 tracks OK");
}
