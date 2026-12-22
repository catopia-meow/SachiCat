import Foundation

/// Focus sessions and the drink / sit reminders. Plain timing rules with no AppKit calls.
/// windows/src/FocusTimer.hpp follows the same rules; change both together.
enum FocusPhase { case off, focus, rest, ready }

enum FocusEvent: Equatable {
    case focusStarted
    case focusDone(drink: Bool)
    case breakDone
    case expired
    case remind(drink: Bool, sit: Bool)
}

struct FocusSettings {
    var focusMinutes = 25
    var breakMinutes = 5
    var drinkMinutes = 0 // 0 = off
    var sitMinutes = 0   // 0 = off
    var sound = true
    var showTimer = true
}

struct FocusTimer {
    static let suspendGap: TimeInterval = 30      // a longer gap between ticks means the Mac slept
    static let awaySeconds: TimeInterval = 300    // no input for this long counts as having got up
    static let presentSeconds: TimeInterval = 60  // reminders wait until someone is there to see them
    static let readyGrace: TimeInterval = 3
    static let readyLimit: TimeInterval = 600

    private(set) var phase = FocusPhase.off
    private(set) var paused = false
    private(set) var remaining: TimeInterval = 0
    private var length: TimeInterval = 0
    private var phaseStarted: TimeInterval = 0
    private var lastTick: TimeInterval?
    private var sinceDrink: TimeInterval = 0
    private var sat: TimeInterval = 0

    var focusing: Bool { phase == .focus && !paused }
    /// 1 at the start of a phase, 0 at its end.
    var fraction: Double { length > 0 ? min(1, max(0, remaining / length)) : 0 }
    var minutesLeft: Int { Int((remaining + 59) / 60) }

    mutating func start(_ settings: FocusSettings, now: TimeInterval) {
        enter(.focus, seconds: Double(settings.focusMinutes) * 60, now: now)
    }

    mutating func stop() {
        phase = .off
        paused = false
        remaining = 0
        length = 0
    }

    mutating func togglePause() {
        if phase == .focus { paused.toggle() }
    }

    /// Ends the current break early.
    mutating func skipBreak(_ settings: FocusSettings, now: TimeInterval) {
        if phase == .rest || phase == .ready { start(settings, now: now) }
    }

    /// Changing an interval starts it again from now.
    mutating func restartDrink() { sinceDrink = 0 }
    mutating func restartSit() { sat = 0 }

    /// `idle` is the number of seconds since the last keyboard or mouse input.
    mutating func tick(_ settings: FocusSettings, now: TimeInterval, idle: TimeInterval) -> FocusEvent? {
        let elapsed = lastTick.map { max(0, now - $0) } ?? 0
        lastTick = now
        let suspended = elapsed > Self.suspendGap
        let away = idle >= Self.awaySeconds || elapsed >= Self.awaySeconds
        let worked = suspended ? 0 : elapsed

        if away || phase == .rest { sat = 0 } else { sat += worked }
        if !away { sinceDrink += worked }

        switch phase {
        case .focus where !paused:
            remaining -= worked
            if remaining <= 0 {
                let drink = drinkDue(settings)
                if drink { sinceDrink = 0 }
                sat = 0
                enter(.rest, seconds: Double(settings.breakMinutes) * 60, now: now)
                return .focusDone(drink: drink)
            }
            return nil // reminders wait for the break
        case .rest:
            remaining -= elapsed // time with the lid closed is still rest
            if remaining <= 0 {
                enter(.ready, seconds: 0, now: now)
                return .breakDone
            }
            return nil
        case .ready:
            if now - idle > phaseStarted + Self.readyGrace {
                start(settings, now: now)
                return .focusStarted
            }
            if now - phaseStarted >= Self.readyLimit {
                stop()
                return .expired
            }
            return nil
        case .focus, .off:
            break
        }

        if idle >= Self.presentSeconds { return nil }
        let drink = drinkDue(settings)
        let sit = settings.sitMinutes > 0 && sat >= Double(settings.sitMinutes) * 60
        if !drink && !sit { return nil }
        if drink { sinceDrink = 0 }
        if sit { sat = 0 }
        return .remind(drink: drink, sit: sit)
    }

    private func drinkDue(_ settings: FocusSettings) -> Bool {
        settings.drinkMinutes > 0 && sinceDrink >= Double(settings.drinkMinutes) * 60
    }

    private mutating func enter(_ next: FocusPhase, seconds: TimeInterval, now: TimeInterval) {
        phase = next
        paused = false
        remaining = seconds
        length = seconds
        phaseStarted = now
    }
}
