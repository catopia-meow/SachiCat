#pragma once
#include <windows.h>

/// Holiday dates in the computer's local time. Keep in step with Sources/Season.swift.
namespace season {

enum class Outfit { None, SantaHat, RedScarf };

/// December 1 up to and including December 26.
inline bool isChristmas(int month, int day) {
    return month == 12 && day >= 1 && day <= 26;
}

inline bool isChristmasNow() {
    SYSTEMTIME local{};
    GetLocalTime(&local);
    return isChristmas(local.wMonth, local.wDay);
}

/// Days since a fixed date, to compare dates across month and year ends.
inline int dayNumber(int year, int month, int day) {
    if (month <= 2) { --year; month += 12; }
    return 365 * year + year / 4 - year / 100 + year / 400 + (153 * (month - 3) + 2) / 5 + day;
}

/// December 31 to January 3, and Chinese New Year's Eve through the Lantern Festival.
inline bool isNewYear(int year, int month, int day) {
    if ((month == 12 && day == 31) || (month == 1 && day <= 3)) return true;
    static constexpr struct { int year, month, day; } springFestivals[] = {
        {2026, 2, 17}, {2027, 2, 6}, {2028, 1, 26}, {2029, 2, 13}, {2030, 2, 3}, {2031, 1, 23}, {2032, 2, 11},
        {2033, 1, 31}, {2034, 2, 19}, {2035, 2, 8}, {2036, 1, 28}, {2037, 2, 15}, {2038, 2, 4}, {2039, 1, 24},
        {2040, 2, 12},
    };
    for (const auto& first : springFestivals) {
        if (first.year != year) continue;
        const int since = dayNumber(year, month, day) - dayNumber(first.year, first.month, first.day);
        return since >= -1 && since <= 14;
    }
    return false;
}

inline Outfit outfitFor(int year, int month, int day) {
    if (isChristmas(month, day)) return Outfit::SantaHat;
    return isNewYear(year, month, day) ? Outfit::RedScarf : Outfit::None;
}

/// 11 pm to 5 am: the cat gets drowsy when left alone.
inline bool isLateNight(int hour) { return hour >= 23 || hour < 5; }

} // namespace season
