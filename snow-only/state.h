#pragma once

namespace flakes {
// Persist "off" separately from OS registration. A stale launch request must
// stay silent, and opening the app by hand must never undo a previous opt-out.
enum Login { fresh = 0, on = 1, off = 2 };
enum class Launch { exit, run, registerOnce };
constexpr Launch plan(bool automatic, int login, bool registered) {
    if (automatic) return login == on && registered ? Launch::run : Launch::exit;
    return login == fresh && !registered ? Launch::registerOnce : Launch::run;
}
constexpr bool paused(int pausedDay, int today) {
    return pausedDay != 0 && pausedDay == today;
}
}
