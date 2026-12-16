#pragma once

namespace snow {
struct Date {
    int year, month, day;
    int key() const { return year * 10000 + month * 100 + day; }
    bool newYear() const { return month == 1 && day == 1; }
    bool inSeason() const { return month == 12 || newYear(); }
    int daysLeft() const {
        if (newYear()) return 0;
        static constexpr int lengths[] = {31,28,31,30,31,30,31,31,30,31,30,31};
        bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
        int n = 1 - day + (month <= 2 && leap);
        for (int i = month - 1; i < 12; ++i) n += lengths[i];
        return n;
    }
    bool shouldGreet(int last, int skipped) const {
        return inSeason() && last != key() && skipped != key();
    }
    int song(int count) const {
        // December 1 is track 0. Continue the rotation on January 1.
        int index = (31 - daysLeft()) % count;
        return index < 0 ? index + count : index;
    }
};
inline const wchar_t* unit(int n) {
    if (n % 100 >= 11 && n % 100 <= 14) return L"дней";
    return n % 10 == 1 ? L"день" : n % 10 >= 2 && n % 10 <= 4 ? L"дня" : L"дней";
}
}
