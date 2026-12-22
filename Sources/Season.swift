import Foundation

/// Holiday dates in the Mac's local time. Keep in step with windows/src/Season.hpp.
enum Season {
    enum Outfit { case none, santaHat, redScarf }

    /// December 1 up to and including December 26.
    static func isChristmas(month: Int, day: Int) -> Bool {
        month == 12 && (1...26).contains(day)
    }

    static var isChristmasNow: Bool {
        let (_, month, day) = localDay(Date())
        return isChristmas(month: month, day: day)
    }

    /// December 31 to January 3, and Chinese New Year's Eve through the Lantern Festival.
    static func isNewYear(year: Int, month: Int, day: Int) -> Bool {
        if (month == 12 && day == 31) || (month == 1 && day <= 3) { return true }
        guard let first = springFestivals[year] else { return false }
        let since = dayNumber(year, month, day) - dayNumber(year, first.month, first.day)
        return (-1...14).contains(since)
    }

    private static let springFestivals: [Int: (month: Int, day: Int)] = [
        2026: (2, 17), 2027: (2, 6), 2028: (1, 26), 2029: (2, 13), 2030: (2, 3), 2031: (1, 23), 2032: (2, 11),
        2033: (1, 31), 2034: (2, 19), 2035: (2, 8), 2036: (1, 28), 2037: (2, 15), 2038: (2, 4), 2039: (1, 24),
        2040: (2, 12)
    ]

    /// Days since a fixed date, to compare dates across month ends.
    private static func dayNumber(_ year: Int, _ month: Int, _ day: Int) -> Int {
        let y = month <= 2 ? year - 1 : year, m = month <= 2 ? month + 12 : month
        let leapDays = y / 4 - y / 100 + y / 400
        let monthDays = (153 * (m - 3) + 2) / 5
        return 365 * y + leapDays + monthDays + day
    }

    static func outfit(on date: Date) -> Outfit {
        let (year, month, day) = localDay(date)
        if isChristmas(month: month, day: day) { return .santaHat }
        return isNewYear(year: year, month: month, day: day) ? .redScarf : .none
    }

    /// 11 pm to 5 am: the cat gets drowsy when left alone.
    static func isLateNight(hour: Int) -> Bool { hour >= 23 || hour < 5 }

    /// Gregorian on purpose: the system calendar may be a Buddhist, Japanese or lunar one.
    private static func localDay(_ date: Date) -> (Int, Int, Int) {
        let parts = Calendar(identifier: .gregorian).dateComponents([.year, .month, .day], from: date)
        return (parts.year ?? 0, parts.month ?? 0, parts.day ?? 0)
    }
}
