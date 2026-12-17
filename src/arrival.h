#pragma once
#include "calendar.h"
#include <cstdint>

namespace snow {
// Only login and unlock arm a greeting. A wake or date change never arms one.
// Use monotonic time for the grace period, local calendar time for the day.
struct Arrival {
    enum class Desktop { locked, unavailable, ready };
    enum class Action { stop, retry, play };
    static constexpr unsigned delayMs = 2000;
    int day = 0;
    uint64_t due = 0;

    void cancel() { day=0; }
    bool arm(Date date,int last,int skipped,uint64_t now) {
        if (!date.shouldGreet(last,skipped)) return false;
        day=date.key();
        due=now+delayMs;
        return true;
    }
    Action check(Date date,int last,int skipped,uint64_t now,Desktop desktop) {
        // Allow a short time for the login desktop to finish loading. Never
        // revive a stale timer after sleep, relocking or crossing midnight.
        if (day!=date.key() || !date.shouldGreet(last,skipped) ||
            desktop==Desktop::locked || now>due+30000) {
            cancel();
            return Action::stop;
        }
        if (now<due || desktop!=Desktop::ready) return Action::retry;
        cancel();
        return Action::play;
    }
};
}
