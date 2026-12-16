#pragma once
#include "calendar.h"
#include <algorithm>
#include <cstdint>
#include <string_view>
#include <vector>

namespace snow {
struct HolidayTracks {
    int eve = -1, january = -1;
    // Match title and performer, not the track's position in a user's folder.
    void identify(int index, std::string_view name) {
        auto ends = [name](std::string_view suffix) {
            return name.size() >= suffix.size() && name.substr(name.size()-suffix.size()) == suffix;
        };
        if (ends(u8"Новогодняя — Дискотека Авария.mp3")) eve = index;
        if (ends(u8"Happy New Year — ABBA.mp3")) january = index;
    }
};

// The same season seed and integer shuffle on both platforms keep the day's
// selection stable across launches, without storing a listening history.
inline int dailyTrack(Date date, int count, HolidayTracks fixed = {}) {
    if (count < 2) return 0;
    if (!date.inSeason()) return date.song(count);
    int target = date.newYear() ? 31 : date.day-1;
    uint32_t state = 0xa278d95bu ^ uint32_t(date.year-date.newYear()) * 0x9e3779b9u;
    auto random = [&state](int n) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return int((uint64_t(state)*uint32_t(n)) >> 32);
    };
    // Deal backwards so the two holiday songs take their slots first.
    // Each block starting on Dec 1, 1+count, ... has its own shuffled deck.
    int picks[32]{};
    std::vector<int> deck(count);
    int available = 0;
    for (int day=31; day>=target; --day) {
        if (day==31 || day/count != (day+1)/count) {
            available=count;
            for (int i=0; i<count; ++i) deck[i]=i;
        }
        int pin = day==31 ? fixed.january : day==30 ? fixed.eve : -1;
        int choice = -1;
        if (pin>=0 && pin<count) {
            for (int i=0; i<available; ++i) if (deck[i]==pin) choice=i;
        }
        if (choice<0) {
            // Keep at least a half-deck gap (up to a week) across reshuffles.
            int gap=std::min(7,std::max(2,count/2));
            int first=random(available);
            for (int k=0; k<available; ++k) {
                int i=(first+k)%available;
                if (day==31 && deck[i]==fixed.eve) continue;
                bool recent=false;
                for (int j=day+1; j<32 && j<day+gap; ++j) recent |= picks[j]==deck[i];
                if (!recent) { choice=i; break; }
            }
            if (choice<0) choice=first;
        }
        picks[day]=deck[choice];
        deck[choice]=deck[--available];
    }
    return picks[target];
}
}
