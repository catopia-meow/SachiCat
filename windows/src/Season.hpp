#pragma once
#include <windows.h>

/// Holiday dates in the computer's local time. Keep in step with Sources/Season.swift.
namespace season {

enum class Outfit { None, SantaHat };

/// December 1 up to and including December 26.
inline bool isChristmas(int month, int day) {
    return month == 12 && day >= 1 && day <= 26;
}

inline bool isChristmasNow() {
    SYSTEMTIME local{};
    GetLocalTime(&local);
    return isChristmas(local.wMonth, local.wDay);
}

inline Outfit outfitFor(int month, int day) {
    return isChristmas(month, day) ? Outfit::SantaHat : Outfit::None;
}

} // namespace season
