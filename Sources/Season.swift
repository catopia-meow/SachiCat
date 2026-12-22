import Foundation

/// Holiday dates in the Mac's local time. Keep in step with windows/src/Season.hpp.
enum Season {
    enum Outfit { case none, santaHat }

    /// December 1 up to and including December 26.
    static func isChristmas(month: Int, day: Int) -> Bool {
        month == 12 && (1...26).contains(day)
    }

    static var isChristmasNow: Bool {
        let (month, day) = monthAndDay(Date())
        return isChristmas(month: month, day: day)
    }

    static func outfit(on date: Date) -> Outfit {
        let (month, day) = monthAndDay(date)
        return isChristmas(month: month, day: day) ? .santaHat : .none
    }

    /// Gregorian on purpose: the system calendar may be a Buddhist, Japanese or lunar one.
    private static func monthAndDay(_ date: Date) -> (Int, Int) {
        let parts = Calendar(identifier: .gregorian).dateComponents([.month, .day], from: date)
        return (parts.month ?? 0, parts.day ?? 0)
    }
}
