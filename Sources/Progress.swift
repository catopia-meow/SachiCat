import Foundation

// Affection, achievements and typing reports. Everything here is a count (how many keys, pets and
// treats, by hour or by day). Which key was pressed is never passed in, so it cannot be stored.
// The rules match windows/src/Progress.hpp; change both together.

struct DayRecord: Codable, Equatable {
    var serial = 0 // days since 1970-01-01, local calendar
    var keys = 0
    var pets = 0
    var treats = 0
    var peakKpm = 0
    var hours = [Int](repeating: 0, count: 24)
    var active: Bool { keys > 0 || pets > 0 || treats > 0 }

    /// Affection earned in one day. Each source is capped so the cat can't be maxed out in an afternoon.
    var points: Int {
        active ? 10 + min(keys / 100, 100) + min(pets * 2, 30) + min(treats * 5, 25) : 0
    }
}

enum Accessory: Int, CaseIterable, Codable {
    case none, bell, bowTie, earBow, fishClip, flowerCrown, crown
    var title: String { ["不戴", "小铃铛", "领结", "蝴蝶结", "小鱼干发夹", "花环", "小皇冠"][rawValue] }
}

struct Achievement {
    enum Goal { case totalKeys, dayKeys, peakKpm, pets, treats, streak, levelReached }
    let title: String
    let rule: String
    let goal: Goal
    let target: Int
    var reward = Accessory.none

    /// The position is the bit saved in the unlocked mask: only ever append.
    static let all: [Achievement] = [
        Achievement(title: "热热手", rule: "累计击键 1,000 次", goal: .totalKeys, target: 1000),
        Achievement(title: "键盘新星", rule: "累计击键 1 万次", goal: .totalKeys, target: 10000, reward: .bell),
        Achievement(title: "十万击", rule: "累计击键 10 万次", goal: .totalKeys, target: 100000, reward: .crown),
        Achievement(title: "百万击", rule: "累计击键 100 万次", goal: .totalKeys, target: 1000000),
        Achievement(title: "高产的一天", rule: "一天击键 1 万次", goal: .dayKeys, target: 10000),
        Achievement(title: "手速起飞", rule: "手速达到 400 KPM", goal: .peakKpm, target: 400),
        Achievement(title: "顺毛高手", rule: "累计摸猫 50 次", goal: .pets, target: 50, reward: .earBow),
        Achievement(title: "专属按摩师", rule: "累计摸猫 500 次", goal: .pets, target: 500),
        Achievement(title: "零食管饱", rule: "累计喂零食 20 次", goal: .treats, target: 20, reward: .fishClip),
        Achievement(title: "首席投喂官", rule: "累计喂零食 100 次", goal: .treats, target: 100),
        Achievement(title: "天天见面", rule: "连续陪伴 7 天", goal: .streak, target: 7, reward: .bowTie),
        Achievement(title: "最爱的人", rule: "好感度升到 Lv.6", goal: .levelReached, target: 6, reward: .flowerCrown)
    ]
}

/// Day numbers on the Gregorian calendar, whatever calendar the Mac is set to.
enum DayNumber {
    private static let utc: Calendar = {
        var calendar = Calendar(identifier: .gregorian)
        calendar.timeZone = TimeZone(identifier: "UTC") ?? TimeZone(secondsFromGMT: 0)!
        return calendar
    }()

    static func serial(year: Int, month: Int, day: Int) -> Int {
        let date = utc.date(from: DateComponents(year: year, month: month, day: day)) ?? Date(timeIntervalSince1970: 0)
        return Int((date.timeIntervalSince1970 / 86400).rounded(.down))
    }

    static func date(_ serial: Int) -> (year: Int, month: Int, day: Int) {
        let parts = utc.dateComponents([.year, .month, .day], from: Date(timeIntervalSince1970: Double(serial) * 86400))
        return (parts.year ?? 1970, parts.month ?? 1, parts.day ?? 1)
    }

    /// The local day and hour right now.
    static func now() -> (serial: Int, hour: Int) {
        let now = Date()
        let local = now.timeIntervalSince1970 + Double(TimeZone.current.secondsFromGMT(for: now))
        let serial = (local / 86400).rounded(.down)
        return (Int(serial), Int((local - serial * 86400) / 3600))
    }

    static func weekday(_ serial: Int) -> Int { ((serial + 3) % 7 + 7) % 7 } // 0 = Monday
    static func weekStart(_ serial: Int) -> Int { serial - weekday(serial) }
}

final class ProgressTracker {
    struct Notice { let title: String; let detail: String }

    static let historyDays = 14 // this week and last week, today included
    static let levels: [(points: Int, name: String)] = [
        (0, "初次见面"), (60, "有点熟了"), (200, "好朋友"), (500, "很亲近"), (1100, "形影不离"), (2400, "最爱的人")
    ]

    /// Everything that is saved.
    struct Counts: Codable {
        var today = DayRecord()
        var history: [DayRecord] = [] // earlier days, oldest first
        var totalKeys = 0
        var totalPets = 0
        var totalTreats = 0
        var pastAffection = 0 // earned before today
        var streak = 0
        var lastActiveDay = 0
        var unlocked = 0
        var celebratedLevel = 1
    }

    private(set) var counts = Counts()
    private(set) var dirty = false       // has counts that are not saved yet
    private(set) var notices: [Notice] = [] // unlocks waiting to be shown above the cat
    private var recentKeys: [Double] = []

    var today: DayRecord { counts.today }

    /// First run with this feature: keep what the older version already counted.
    func adoptEarlierCounts(todayKeys: Int, petCount: Int) {
        counts.today.keys = max(0, todayKeys)
        counts.totalKeys = counts.today.keys
        counts.totalPets = max(0, petCount)
        counts.pastAffection = min(counts.totalPets, 200)
        if counts.today.active { touch() }
        // Start at the level those counts are worth instead of announcing it.
        counts.celebratedLevel = level
        dirty = true
    }

    func beginDay(_ serial: Int) {
        if serial == counts.today.serial { return }
        // Flying west or a small clock fix can step back over midnight: stay on the later day.
        if counts.today.serial - serial == 1 { return }
        if counts.today.serial != 0 {
            counts.pastAffection += counts.today.points
            if counts.today.active { counts.history.append(counts.today) }
        }
        counts.history.removeAll { $0.serial >= serial || $0.serial <= serial - Self.historyDays }
        counts.today = DayRecord()
        counts.today.serial = serial
        dirty = true
    }

    func addKey(day: Int, hour: Int, at now: Double) {
        beginDay(day)
        counts.today.keys += 1
        counts.today.hours[max(0, min(23, hour))] += 1
        counts.totalKeys += 1
        recentKeys.append(now)
        if let first = recentKeys.firstIndex(where: { now - $0 <= 10 }), first > 0 { recentKeys.removeFirst(first) }
        counts.today.peakKpm = max(counts.today.peakKpm, recentKeys.count * 6)
        touch()
    }

    func addPets(day: Int, count: Int) {
        guard count > 0 else { return }
        beginDay(day)
        counts.today.pets += count
        counts.totalPets += count
        touch()
    }

    func addTreat(day: Int) {
        beginDay(day)
        counts.today.treats += 1
        counts.totalTreats += 1
        touch()
    }

    private func touch() {
        dirty = true
        let day = counts.today.serial
        if counts.lastActiveDay == day { return }
        counts.streak = counts.lastActiveDay == day - 1 ? counts.streak + 1 : 1
        counts.lastActiveDay = day
    }

    var affection: Int { counts.pastAffection + counts.today.points }
    var level: Int {
        let points = affection
        return max(1, Self.levels.lastIndex { points >= $0.points }.map { $0 + 1 } ?? 1)
    }
    var levelTitle: String { "Lv.\(level) \(Self.levels[level - 1].name)" }
    /// 0...1 on the way to the next level.
    var levelFraction: Double {
        let current = level
        if current == Self.levels.count { return 1 }
        let from = Self.levels[current - 1].points, to = Self.levels[current].points
        return Double(affection - from) / Double(to - from)
    }
    /// Days in a row up to today. A streak that lapsed counts as zero until the next activity.
    var currentStreak: Int { counts.lastActiveDay >= counts.today.serial - 1 ? counts.streak : 0 }

    func isUnlocked(_ achievement: Int) -> Bool { counts.unlocked & (1 << achievement) != 0 }
    var unlockedCount: Int { Achievement.all.indices.filter(isUnlocked).count }

    func progress(toward item: Achievement) -> Int {
        switch item.goal {
        case .totalKeys: return counts.totalKeys
        case .dayKeys: return counts.today.keys
        case .peakKpm: return counts.today.peakKpm
        case .pets: return counts.totalPets
        case .treats: return counts.totalTreats
        case .streak: return currentStreak
        case .levelReached: return level
        }
    }

    func owns(_ item: Accessory) -> Bool {
        item == .none || Achievement.all.indices.contains { Achievement.all[$0].reward == item && isUnlocked($0) }
    }

    /// Records newly reached goals and queues their notices. Call about once per second.
    func update() {
        for (index, item) in Achievement.all.enumerated() where !isUnlocked(index) && progress(toward: item) >= item.target {
            counts.unlocked |= 1 << index
            dirty = true
            let detail = item.reward == .none ? item.rule : "获得\(item.reward.title)，在「小配饰」里戴上"
            notices.append(Notice(title: "解锁成就「\(item.title)」", detail: detail))
        }
        let now = level
        if now > counts.celebratedLevel {
            notices.append(Notice(title: "好感度升到 Lv.\(now)", detail: Self.levels[now - 1].name))
            counts.celebratedLevel = now
            dirty = true
        }
    }

    func dismissNotice() {
        if !notices.isEmpty { notices.removeFirst() }
    }

    /// The counts for one day; an empty record when nothing was kept for it.
    func day(_ serial: Int) -> DayRecord {
        if serial == counts.today.serial { return counts.today }
        if let record = counts.history.first(where: { $0.serial == serial }) { return record }
        var empty = DayRecord()
        empty.serial = serial
        return empty
    }
    var oldestDay: Int { counts.today.serial - Self.historyDays + 1 }

    // MARK: - Storage

    private static let key = "KuroCat.Progress"

    /// Loads the saved counts, or starts from what an earlier version had already counted.
    static func load(todayKeys: Int, petCount: Int) -> ProgressTracker {
        let tracker = ProgressTracker()
        let saved = UserDefaults.standard.data(forKey: key).flatMap { try? JSONDecoder().decode(Counts.self, from: $0) }
        if let saved, saved.today.hours.count == 24, saved.history.allSatisfy({ $0.hours.count == 24 }) {
            tracker.counts = saved
            tracker.beginDay(DayNumber.now().serial)
        } else {
            tracker.beginDay(DayNumber.now().serial)
            tracker.adoptEarlierCounts(todayKeys: todayKeys, petCount: petCount)
        }
        return tracker
    }

    func save() {
        guard let data = try? JSONEncoder().encode(counts) else { return }
        UserDefaults.standard.set(data, forKey: Self.key)
        dirty = false
    }
}

// MARK: - Text shared by the menu and the cards

func grouped(_ value: Int) -> String {
    var text = String(value)
    var index = text.count - 3
    while index > 0 {
        text.insert(",", at: text.index(text.startIndex, offsetBy: index))
        index -= 3
    }
    return text
}

func catRemark(keys: Int) -> String {
    switch keys {
    case ..<1: return "这天没怎么敲键盘，那就多摸摸我。"
    case ..<1000: return "热身完成，慢慢来。"
    case ..<5000: return "节奏刚刚好，我陪着你。"
    case ..<10000: return "敲了这么多，记得喝水。"
    default: return "我的爪子都看累了，快歇一会儿。"
    }
}
