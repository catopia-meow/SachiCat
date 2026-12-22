#pragma once
#include <windows.h>
#include <cstdio>
#include <string>
#include "Progress.hpp"

// Today's keystroke count and the lifetime petting count, kept in the registry so a restart or an
// update does not reset them. Uses the same names as the macOS build's UserDefaults keys
// (StatsDay, TodayKeys, PetCount) under the app's original HKCU\Software\KuroCat key.
namespace stats {

inline std::wstring today() {
    SYSTEMTIME local{};
    GetLocalTime(&local);
    wchar_t text[16];
    std::swprintf(text, 16, L"%04u-%02u-%02u", local.wYear, local.wMonth, local.wDay);
    return text;
}

struct Snapshot {
    std::wstring day;
    int todayKeys = 0;
    int petCount = 0;
    bool operator==(const Snapshot& other) const {
        return day == other.day && todayKeys == other.todayKeys && petCount == other.petCount;
    }
    bool operator!=(const Snapshot& other) const { return !(*this == other); }
};

/// Loads the saved counts. Keystrokes from an earlier day start again at zero.
inline Snapshot load() {
    Snapshot snapshot;
    snapshot.day = today();
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\KuroCat", 0, KEY_READ, &key) != ERROR_SUCCESS) return snapshot;
    DWORD value = 0, size = sizeof(value);
    if (RegQueryValueExW(key, L"PetCount", nullptr, nullptr, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS)
        snapshot.petCount = static_cast<int>(value);
    wchar_t savedDay[32] = {};
    DWORD type = 0, daySize = sizeof(savedDay) - sizeof(wchar_t);
    if (RegQueryValueExW(key, L"StatsDay", nullptr, &type, reinterpret_cast<BYTE*>(savedDay), &daySize) == ERROR_SUCCESS &&
        type == REG_SZ && snapshot.day == savedDay) {
        size = sizeof(value);
        if (RegQueryValueExW(key, L"TodayKeys", nullptr, nullptr, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS)
            snapshot.todayKeys = static_cast<int>(value);
    }
    RegCloseKey(key);
    return snapshot;
}

inline void save(const Snapshot& snapshot) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\KuroCat", 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    DWORD keys = static_cast<DWORD>(snapshot.todayKeys), pets = static_cast<DWORD>(snapshot.petCount);
    RegSetValueExW(key, L"StatsDay", 0, REG_SZ, reinterpret_cast<const BYTE*>(snapshot.day.c_str()),
                   static_cast<DWORD>((snapshot.day.size() + 1) * sizeof(wchar_t)));
    RegSetValueExW(key, L"TodayKeys", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&keys), sizeof(keys));
    RegSetValueExW(key, L"PetCount", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&pets), sizeof(pets));
    RegCloseKey(key);
}

// MARK: - Affection, achievements and reports (counts only, see Progress.hpp)

inline int32_t todaySerial() {
    SYSTEMTIME local{};
    GetLocalTime(&local);
    return progress::serialFromDate(local.wYear, local.wMonth, local.wDay);
}

inline int currentHour() {
    SYSTEMTIME local{};
    GetLocalTime(&local);
    return local.wHour;
}

inline void saveProgress(progress::Tracker& tracker) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\KuroCat", 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    auto write = [&](const wchar_t* name, DWORD type, const void* data, size_t size) {
        RegSetValueExW(key, name, 0, type, static_cast<const BYTE*>(data), static_cast<DWORD>(size));
    };
    auto writeCount = [&](const wchar_t* name, int32_t value) { write(name, REG_DWORD, &value, sizeof(value)); };
    std::vector<progress::DayRecord> days = tracker.history;
    days.push_back(tracker.today);
    write(L"DailyCounts", REG_BINARY, days.data(), days.size() * sizeof(progress::DayRecord));
    write(L"TotalKeys", REG_QWORD, &tracker.totalKeys, sizeof(tracker.totalKeys));
    writeCount(L"TotalPets", tracker.totalPets);
    writeCount(L"TotalTreats", tracker.totalTreats);
    writeCount(L"PastAffection", tracker.pastAffection);
    writeCount(L"Streak", tracker.streak);
    writeCount(L"LastActiveDay", tracker.lastActiveDay);
    writeCount(L"Achievements", static_cast<int32_t>(tracker.unlocked));
    writeCount(L"CelebratedLevel", tracker.celebratedLevel);
    RegCloseKey(key);
    tracker.dirty = false;
}

/// Loads the saved counts, or starts from what an earlier version had already counted.
inline progress::Tracker loadProgress(const Snapshot& earlier) {
    progress::Tracker tracker;
    HKEY key = nullptr;
    bool found = false;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\KuroCat", 0, KEY_READ, &key) == ERROR_SUCCESS) {
        auto readCount = [&](const wchar_t* name, int32_t fallback) {
            int32_t value = fallback;
            DWORD type = 0, size = sizeof(value);
            const bool ok = RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
                            type == REG_DWORD;
            return ok ? value : fallback;
        };
        std::vector<progress::DayRecord> days(progress::HistoryDays + 1);
        DWORD type = 0, size = static_cast<DWORD>(days.size() * sizeof(progress::DayRecord));
        found = RegQueryValueExW(key, L"DailyCounts", nullptr, &type, reinterpret_cast<BYTE*>(days.data()), &size) == ERROR_SUCCESS &&
                type == REG_BINARY && size >= sizeof(progress::DayRecord) && size % sizeof(progress::DayRecord) == 0;
        if (found) {
            days.resize(size / sizeof(progress::DayRecord));
            tracker.today = days.back();
            days.pop_back();
            tracker.history = std::move(days);
            size = sizeof(tracker.totalKeys);
            if (RegQueryValueExW(key, L"TotalKeys", nullptr, &type, reinterpret_cast<BYTE*>(&tracker.totalKeys), &size) != ERROR_SUCCESS)
                tracker.totalKeys = tracker.today.keys;
            tracker.totalPets = readCount(L"TotalPets", earlier.petCount);
            tracker.totalTreats = readCount(L"TotalTreats", 0);
            tracker.pastAffection = readCount(L"PastAffection", 0);
            tracker.streak = readCount(L"Streak", 0);
            tracker.lastActiveDay = readCount(L"LastActiveDay", 0);
            tracker.unlocked = static_cast<uint32_t>(readCount(L"Achievements", 0));
            tracker.celebratedLevel = readCount(L"CelebratedLevel", 1);
        }
        RegCloseKey(key);
    }
    tracker.beginDay(todaySerial());
    if (!found) tracker.adoptEarlierCounts(earlier.todayKeys, earlier.petCount);
    return tracker;
}

} // namespace stats
