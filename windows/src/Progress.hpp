#pragma once
#include <algorithm>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

// Affection, achievements and typing reports. Everything here is a count (how many keys, pets and
// treats, by hour or by day). Which key was pressed is never passed in, so it cannot be stored.
// The rules match Sources/Progress.swift; change both together. No Windows API is used here so the
// rules can be tested on their own; Stats.hpp keeps the data in the registry.
namespace progress {

constexpr int HistoryDays = 14; // this week and last week, today included

struct DayRecord {
    int32_t serial = 0; // days since 1970-01-01, local calendar
    int32_t keys = 0;
    int32_t pets = 0;
    int32_t treats = 0;
    int32_t peakKpm = 0;
    int32_t hours[24] = {};
    bool active() const { return keys > 0 || pets > 0 || treats > 0; }
};
static_assert(sizeof(DayRecord) == 29 * sizeof(int32_t), "DayRecord is stored as raw 32-bit counts");

/// Affection earned in one day. Each source is capped so the cat can't be maxed out in an afternoon.
inline int dailyPoints(const DayRecord& day) {
    if (!day.active()) return 0;
    return 10 + std::min(day.keys / 100, 100) + std::min(day.pets * 2, 30) + std::min(day.treats * 5, 25);
}

struct Level { int points; const wchar_t* name; };
constexpr Level Levels[] = {
    {0, L"初次见面"}, {60, L"有点熟了"}, {200, L"好朋友"}, {500, L"很亲近"}, {1100, L"形影不离"}, {2400, L"最爱的人"},
};
constexpr int LevelCount = 6;

enum class Accessory : int { None, Bell, BowTie, EarBow, FishClip, FlowerCrown, Crown };
constexpr int AccessoryCount = 7;
inline const wchar_t* accessoryName(Accessory item) {
    constexpr const wchar_t* names[] = {L"不戴", L"小铃铛", L"领结", L"蝴蝶结", L"小鱼干发夹", L"花环", L"小皇冠"};
    return names[(int)item];
}

enum class Goal { TotalKeys, DayKeys, PeakKpm, Pets, Treats, Streak, LevelReached };
struct Achievement {
    const wchar_t* title;
    const wchar_t* rule;
    Goal goal;
    int target;
    Accessory reward;
};
// The position is the bit saved in the unlocked mask: only ever append.
constexpr Achievement Achievements[] = {
    {L"热热手", L"累计击键 1,000 次", Goal::TotalKeys, 1000, Accessory::None},
    {L"键盘新星", L"累计击键 1 万次", Goal::TotalKeys, 10000, Accessory::Bell},
    {L"十万击", L"累计击键 10 万次", Goal::TotalKeys, 100000, Accessory::Crown},
    {L"百万击", L"累计击键 100 万次", Goal::TotalKeys, 1000000, Accessory::None},
    {L"高产的一天", L"一天击键 1 万次", Goal::DayKeys, 10000, Accessory::None},
    {L"手速起飞", L"手速达到 400 KPM", Goal::PeakKpm, 400, Accessory::None},
    {L"顺毛高手", L"累计摸猫 50 次", Goal::Pets, 50, Accessory::EarBow},
    {L"专属按摩师", L"累计摸猫 500 次", Goal::Pets, 500, Accessory::None},
    {L"零食管饱", L"累计喂零食 20 次", Goal::Treats, 20, Accessory::FishClip},
    {L"首席投喂官", L"累计喂零食 100 次", Goal::Treats, 100, Accessory::None},
    {L"天天见面", L"连续陪伴 7 天", Goal::Streak, 7, Accessory::BowTie},
    {L"最爱的人", L"好感度升到 Lv.6", Goal::LevelReached, 6, Accessory::FlowerCrown},
};
constexpr int AchievementCount = 12;

// MARK: - Calendar (Howard Hinnant's civil-day algorithms)

inline int32_t serialFromDate(int year, int month, int day) {
    year -= month <= 2;
    const int era = (year >= 0 ? year : year - 399) / 400;
    const int yoe = year - era * 400;
    const int doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    return era * 146097 + (yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}

struct Date { int year, month, day; };
inline Date dateFromSerial(int32_t serial) {
    const int z = serial + 719468;
    const int era = (z >= 0 ? z : z - 146096) / 146097;
    const int doe = z - era * 146097;
    const int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int mp = (5 * doy + 2) / 153;
    const int month = mp < 10 ? mp + 3 : mp - 9;
    return {yoe + era * 400 + (month <= 2), month, doy - (153 * mp + 2) / 5 + 1};
}

inline int weekday(int32_t serial) { return ((serial + 3) % 7 + 7) % 7; } // 0 = Monday
inline int32_t weekStart(int32_t serial) { return serial - weekday(serial); }

// MARK: - Tracker

struct Notice { std::wstring title, detail; };

class Tracker {
public:
    DayRecord today;
    std::vector<DayRecord> history; // earlier days, oldest first
    int64_t totalKeys = 0;
    int32_t totalPets = 0;
    int32_t totalTreats = 0;
    int32_t pastAffection = 0; // earned before today
    int32_t streak = 0;
    int32_t lastActiveDay = 0;
    uint32_t unlocked = 0;
    int32_t celebratedLevel = 1;

    bool dirty = false;            // has counts that are not saved yet
    std::deque<Notice> notices;    // unlocks waiting to be shown above the cat

    /// First run with this feature: keep what the older version already counted.
    void adoptEarlierCounts(int todayKeys, int petCount) {
        today.keys = std::max(0, todayKeys);
        totalKeys = today.keys;
        totalPets = std::max(0, petCount);
        pastAffection = std::min<int32_t>(totalPets, 200);
        if (today.active()) touch();
        // Start at the level those counts are worth instead of announcing it.
        celebratedLevel = level();
        dirty = true;
    }

    void beginDay(int32_t serial) {
        if (serial == today.serial) return;
        // Flying west or a small clock fix can step back over midnight: stay on the later day.
        if (today.serial - serial == 1) return;
        if (today.serial != 0) {
            pastAffection += dailyPoints(today);
            if (today.active()) history.push_back(today);
        }
        history.erase(std::remove_if(history.begin(), history.end(), [&](const DayRecord& day) {
            return day.serial >= serial || day.serial <= serial - HistoryDays;
        }), history.end());
        today = DayRecord{};
        today.serial = serial;
        dirty = true;
    }

    void addKey(int32_t serial, int hour, double now) {
        beginDay(serial);
        ++today.keys;
        ++today.hours[std::clamp(hour, 0, 23)];
        ++totalKeys;
        recentKeys_.push_back(now);
        while (now - recentKeys_.front() > 10.0) recentKeys_.pop_front();
        today.peakKpm = std::max<int32_t>(today.peakKpm, (int32_t)recentKeys_.size() * 6);
        touch();
    }

    void addPets(int32_t serial, int count) {
        if (count <= 0) return;
        beginDay(serial);
        today.pets += count;
        totalPets += count;
        touch();
    }

    void addTreat(int32_t serial) {
        beginDay(serial);
        ++today.treats;
        ++totalTreats;
        touch();
    }

    int affection() const { return pastAffection + dailyPoints(today); }
    int level() const {
        int result = 1;
        while (result < LevelCount && affection() >= Levels[result].points) ++result;
        return result;
    }
    /// 0...1 on the way to the next level.
    float levelFraction() const {
        const int current = level();
        if (current == LevelCount) return 1.0f;
        const int from = Levels[current - 1].points, to = Levels[current].points;
        return (float)(affection() - from) / (float)(to - from);
    }
    /// Days in a row up to today. A streak that lapsed counts as zero until the next activity.
    int currentStreak() const { return lastActiveDay >= today.serial - 1 ? streak : 0; }

    bool isUnlocked(int achievement) const { return (unlocked >> achievement) & 1u; }
    int64_t progressToward(const Achievement& item) const {
        switch (item.goal) {
            case Goal::TotalKeys: return totalKeys;
            case Goal::DayKeys: return today.keys;
            case Goal::PeakKpm: return today.peakKpm;
            case Goal::Pets: return totalPets;
            case Goal::Treats: return totalTreats;
            case Goal::Streak: return currentStreak();
            case Goal::LevelReached: return level();
        }
        return 0;
    }
    int unlockedCount() const {
        int count = 0;
        for (int i = 0; i < AchievementCount; ++i) count += isUnlocked(i);
        return count;
    }
    bool owns(Accessory item) const {
        if (item == Accessory::None) return true;
        for (int i = 0; i < AchievementCount; ++i)
            if (Achievements[i].reward == item && isUnlocked(i)) return true;
        return false;
    }

    /// Records newly reached goals and queues their notices. Call about once per second.
    void update() {
        for (int i = 0; i < AchievementCount; ++i) {
            const Achievement& item = Achievements[i];
            if (isUnlocked(i) || progressToward(item) < item.target) continue;
            unlocked |= 1u << i;
            dirty = true;
            std::wstring detail = item.reward == Accessory::None ? std::wstring(item.rule)
                : std::wstring(L"获得") + accessoryName(item.reward) + L"，在「小配饰」里戴上";
            notices.push_back({std::wstring(L"解锁成就「") + item.title + L"」", detail});
        }
        const int now = level();
        if (now > celebratedLevel) {
            notices.push_back({L"好感度升到 Lv." + std::to_wstring(now), Levels[now - 1].name});
            celebratedLevel = now;
            dirty = true;
        }
    }

    /// The counts for one day; an empty record when nothing was kept for it.
    DayRecord day(int32_t serial) const {
        if (serial == today.serial) return today;
        for (const auto& record : history) if (record.serial == serial) return record;
        DayRecord empty;
        empty.serial = serial;
        return empty;
    }
    int32_t oldestDay() const { return today.serial - HistoryDays + 1; }

private:
    std::deque<double> recentKeys_;

    void touch() {
        dirty = true;
        if (lastActiveDay == today.serial) return;
        streak = lastActiveDay == today.serial - 1 ? streak + 1 : 1;
        lastActiveDay = today.serial;
    }
};

// MARK: - Text shared by the menu and the cards

inline std::wstring grouped(int64_t value) {
    std::wstring text = std::to_wstring(value);
    for (int i = (int)text.size() - 3; i > 0; i -= 3) text.insert((size_t)i, L",");
    return text;
}

inline std::wstring levelTitle(const Tracker& tracker) {
    const int level = tracker.level();
    return L"Lv." + std::to_wstring(level) + L" " + Levels[level - 1].name;
}

inline const wchar_t* catRemark(int keys) {
    if (keys == 0) return L"这天没怎么敲键盘，那就多摸摸我。";
    if (keys < 1000) return L"热身完成，慢慢来。";
    if (keys < 5000) return L"节奏刚刚好，我陪着你。";
    if (keys < 10000) return L"敲了这么多，记得喝水。";
    return L"我的爪子都看累了，快歇一会儿。";
}

} // namespace progress
