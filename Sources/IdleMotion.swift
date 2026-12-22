import CoreGraphics
import QuartzCore

// Little things the cat does on its own while nobody uses the computer: washing, stretching,
// yawning and stalking the pointer. CatPhysics adds the pose to its own spring targets.
// Keep in step with windows/src/IdleMotion.hpp.

enum IdleMotion {
    case none, groom, stretch, yawn, chase

    var duration: CGFloat {
        switch self {
        case .none: return 0
        case .groom: return 5.0
        case .stretch: return 3.4
        case .yawn: return 2.8
        case .chase: return 4.4
        }
    }
}

struct IdlePose {
    var hold: CGFloat = 0                    // 0 = look around as usual, 1 = head follows yaw/pitch/tilt below
    var yaw: CGFloat = 0, pitch: CGFloat = 0, tilt: CGFloat = 0
    var drop: CGFloat = 0, squash: CGFloat = 0, lean: CGFloat = 0 // added to head height, body squash and body tilt
    var eyes: CGFloat = 0, mouth: CGFloat = 0, tongue: CGFloat = 0
    var wash: CGFloat = 0, wipe: CGFloat = 0 // right paw at the mouth, then over the cheek
    var arms: CGFloat = 0                    // both paws raised overhead
    var hunt: CGFloat = 0, swat: CGFloat = 0 // crouch, then the near paw reaches for the pointer
}

struct IdleMotions {
    private(set) var current = IdleMotion.none
    private(set) var startedAt: CFTimeInterval = 0
    private var previous = IdleMotion.none
    private var age: CGFloat = 0, fade: CGFloat = 1, wait: CGFloat = 0
    private var requested = false, fading = false, settled = false

    /// A requested motion plays to its end even if the user is typing; a random one gives way.
    mutating func start(_ motion: IdleMotion, now: CFTimeInterval, requested: Bool = false) {
        current = motion
        previous = motion
        startedAt = now
        self.requested = requested
        fading = false
        age = 0
        fade = 1
    }

    /// `roll` and `delay` are random numbers in 0..<1. `mayUsePaws` is false while a paw holds the pen.
    mutating func step(dt: CGFloat, now: CFTimeInterval, awake: Bool, idle: Bool, interrupted: Bool,
                       mayUsePaws: Bool, pointerNear: Bool, sleepy: Bool, roll: CGFloat, delay: CGFloat) {
        if current != .none {
            age += dt
            if !awake || (interrupted && !requested) { fading = true }
            if fading { fade -= dt * 6 }
            if fade <= 0 || age >= current.duration {
                current = .none
                wait = 5 + 6 * delay
            }
            return
        }
        guard awake && idle else {
            settled = false
            return
        }
        if !settled {
            settled = true
            wait = 4 + 5 * delay
        }
        wait -= dt
        if wait <= 0 {
            start(choose(mayUsePaws: mayUsePaws, pointerNear: pointerNear, sleepy: sleepy, roll: roll), now: now)
        }
    }

    var pose: IdlePose {
        var p = IdlePose()
        let t = age, end = current.duration
        // Rises over `up` seconds from `a` and is gone again at `b`.
        func during(_ a: CGFloat, _ up: CGFloat, _ b: CGFloat, _ down: CGFloat) -> CGFloat {
            Self.ease((t - a) / up) * Self.ease((b - t) / down)
        }
        switch current {
        case .none:
            return p
        case .yawn:
            let open = during(0, 0.8, end, 0.8)
            p.hold = open
            p.pitch = -0.62
            p.tilt = 0.05 * open
            p.drop = -4 * open
            p.squash = 0.035 * open
            p.eyes = during(0.15, 0.6, end - 0.1, 0.5)
            p.mouth = during(0.35, 0.65, end - 0.45, 0.4)
        case .stretch:
            let up = during(0.25, 0.75, end, 0.7)
            let ready = during(0, 0.25, 0.65, 0.35)
            let strain = during(0.95, 0.3, end - 0.75, 0.3)
            p.hold = during(0, 0.35, end, 0.5)
            p.pitch = -0.42
            p.tilt = 0.09 * sin(t * 2.6) * strain
            p.lean = 0.05 * sin(t * 2.6) * strain
            p.drop = 5 * ready - 7 * up
            let tremble = 0.006 * strain * sin(t * 34)
            p.squash = 0.09 * up - 0.07 * ready + tremble
            p.eyes = during(0.2, 0.5, end - 0.2, 0.4)
            p.mouth = 0.55 * during(1.0, 0.4, end - 0.9, 0.35)
            p.arms = up
        case .groom:
            p.wash = during(0, 0.5, end, 0.5)
            // Lick the paw, wipe the cheek, and once more.
            let round = t.truncatingRemainder(dividingBy: 2.5)
            let licking = Self.ease((round - 0.35) / 0.15) * Self.ease((1.3 - round) / 0.2)
            let wiping = Self.ease((round - 1.3) / 0.2) * Self.ease((2.4 - round) / 0.2)
            p.tongue = p.wash * licking * (0.5 - 0.5 * cos(t * 15))
            p.wipe = wiping * (0.5 - 0.5 * cos((round - 1.3) * 11.5))
            p.hold = p.wash
            p.yaw = 0.24
            p.pitch = 0.20 + 0.10 * licking * cos(t * 15)
            p.tilt = 0.17 + 0.05 * wiping
            p.eyes = p.wash
        case .chase:
            p.hunt = during(0, 0.6, end, 0.7)
            p.lean = 0.045 * sin(t * 13) * during(0.7, 0.2, 1.6, 0.2)
            for at: CGFloat in [1.6, 2.3, 2.9] { p.swat = max(p.swat, during(at, 0.13, at + 0.5, 0.28)) }
        }
        let faded: [WritableKeyPath<IdlePose, CGFloat>] = [\.hold, \.drop, \.squash, \.lean, \.eyes, \.mouth,
                                                           \.tongue, \.wash, \.arms, \.hunt, \.swat]
        for value in faded { p[keyPath: value] *= fade }
        return p
    }

    private static func ease(_ x: CGFloat) -> CGFloat {
        let t = min(1, max(0, x))
        return t * t * (3 - 2 * t)
    }

    private func choose(mayUsePaws: Bool, pointerNear: Bool, sleepy: Bool, roll: CGFloat) -> IdleMotion {
        var options: [IdleMotion] = []
        if mayUsePaws {
            options += [.groom, .stretch]
            if pointerNear && !sleepy { options.append(.chase) }
        }
        options.append(.yawn)
        if sleepy { options += [.yawn, .yawn] }
        options.removeAll { $0 == previous }
        if options.isEmpty { return .yawn }
        return options[min(options.count - 1, Int(roll * CGFloat(options.count)))]
    }
}
