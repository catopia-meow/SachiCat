import AppKit

/// The focus companion: runs FocusTimer, poses the cat for each phase, and draws the small
/// countdown and speech bubble. Windows counterpart: windows/src/Focus.hpp.
final class FocusCompanion: NSObject {
    struct Notice {
        let title: String
        let detail: String
    }

    private static let lengths = [(focus: 25, rest: 5), (focus: 45, rest: 10), (focus: 60, rest: 15)]
    private static let intervals = [0, 30, 45, 60, 90]
    private static let napDelay: TimeInterval = 6 // long enough for the stretch to finish
    private static let breakBubble: TimeInterval = 15
    private static let reminderBubble: TimeInterval = 10
    private static let startBubble: TimeInterval = 4

    private(set) var settings = FocusSettings()
    private(set) var timer = FocusTimer()
    /// Called for every message, so the app can show it elsewhere while the cat is hidden.
    var onNotice: ((Notice) -> Void)?

    private let physics: CatPhysics
    private let defaults: UserDefaults
    private var updateTimer: Timer?
    private var lengthOfRound = 0
    private var napAt: TimeInterval?
    private var napping = false
    private var bubble: (notice: Notice, from: TimeInterval, until: TimeInterval)?

    init(physics: CatPhysics, defaults: UserDefaults = .standard) {
        self.physics = physics
        self.defaults = defaults
        super.init()
        func read(_ key: String, _ fallback: Int, _ range: ClosedRange<Int>) -> Int {
            guard let value = defaults.object(forKey: "KuroCat." + key) as? Int else { return fallback }
            return min(range.upperBound, max(range.lowerBound, value))
        }
        settings.focusMinutes = read("FocusMinutes", settings.focusMinutes, 1...180)
        settings.breakMinutes = read("FocusBreakMinutes", settings.breakMinutes, 1...60)
        settings.drinkMinutes = read("DrinkReminderMinutes", settings.drinkMinutes, 0...240)
        settings.sitMinutes = read("SitReminderMinutes", settings.sitMinutes, 0...240)
        settings.sound = read("FocusSound", 1, 0...1) != 0
        settings.showTimer = read("FocusShowTimer", 1, 0...1) != 0
    }

    /// Has its own slow timer, because the render loop stops while the cat is hidden.
    func begin() {
        let timer = Timer(timeInterval: 0.5, repeats: true) { [weak self] _ in
            self?.update(now: Self.clock(), idle: Self.idleSeconds())
        }
        timer.tolerance = 0.1
        RunLoop.main.add(timer, forMode: .common)
        updateTimer = timer
    }

    /// Wall-clock time, which keeps counting while the Mac sleeps.
    static func clock() -> TimeInterval { Date().timeIntervalSinceReferenceDate }

    /// Seconds since any keyboard or mouse input. Needs no Input Monitoring permission.
    private static func idleSeconds() -> TimeInterval {
        CGEventSource.secondsSinceLastEventType(.combinedSessionState, eventType: CGEventType(rawValue: ~0)!)
    }

    func update(now: TimeInterval, idle: TimeInterval) {
        let roundMinutes = lengthOfRound
        switch timer.tick(settings, now: now, idle: idle) {
        case .focusDone(let drink)?:
            recordRound(minutes: roundMinutes)
            if physics.sleeping && !physics.ignoring { physics.wake() }
            _ = physics.startStretch()
            napAt = now + Self.napDelay
            say("专注完成，休息 \(settings.breakMinutes) 分钟", drink ? "喝口水，起来走走" : "起来走走，看看远处",
                now: now, seconds: Self.breakBubble)
        case .breakDone?:
            endNap()
            _ = physics.startStretch()
            say("休息结束", "动动键盘或鼠标，就开始下一轮", now: now, seconds: Self.breakBubble)
        case .focusStarted?:
            beginRound(now: now)
        case .remind(let drink, let sit)?:
            if !physics.sleeping { _ = physics.startStretch() }
            if drink && sit {
                say("歇一歇吧", "喝口水，起来走走", now: now, seconds: Self.reminderBubble)
            } else if drink {
                say("该喝水啦", "喝一口再继续吧", now: now, seconds: Self.reminderBubble)
            } else {
                say("坐了好久啦", "起来走走，活动一下", now: now, seconds: Self.reminderBubble)
            }
        case .expired?, nil:
            break
        }
        if let due = napAt, now >= due {
            napAt = nil
            if timer.phase == .rest && CatSettings.shared.deskMode != .arcade && physics.usingDesk {
                physics.sleep()
                napping = true
            }
        }
        if !physics.sleeping { napping = false }
        physics.quietCompanion = timer.focusing
    }

    /// True while a speech bubble is up.
    var speaking: Bool { bubble.map { Self.clock() < $0.until } ?? false }

    private func beginRound(now: TimeInterval) {
        lengthOfRound = settings.focusMinutes
        napAt = nil
        napping = false
        if physics.sleeping && !physics.ignoring { physics.wake() }
        bubble = (Notice(title: "开始专注", detail: "我在这儿陪你"), now, now + Self.startBubble)
    }

    /// Only wakes the cat from the nap that the break started, never from one the user asked for.
    private func endNap() {
        napAt = nil
        if napping && physics.sleeping { physics.wake() }
        napping = false
    }

    private func say(_ title: String, _ detail: String, now: TimeInterval, seconds: TimeInterval) {
        let notice = Notice(title: title, detail: detail)
        bubble = (notice, now, now + seconds)
        if settings.sound { NSSound(named: "Glass")?.play() }
        onNotice?(notice)
    }

    // MARK: - Today's sessions

    private static func today() -> String {
        let parts = Calendar.current.dateComponents([.year, .month, .day], from: Date())
        return String(format: "%04d-%02d-%02d", parts.year ?? 0, parts.month ?? 0, parts.day ?? 0)
    }

    private var recordedToday: Bool { defaults.string(forKey: "KuroCat.FocusDay") == Self.today() }
    var roundsToday: Int { recordedToday ? defaults.integer(forKey: "KuroCat.FocusRounds") : 0 }
    var minutesToday: Int { recordedToday ? defaults.integer(forKey: "KuroCat.FocusTotalMinutes") : 0 }

    private func recordRound(minutes: Int) {
        let rounds = roundsToday + 1, total = minutesToday + minutes
        defaults.set(Self.today(), forKey: "KuroCat.FocusDay")
        defaults.set(rounds, forKey: "KuroCat.FocusRounds")
        defaults.set(total, forKey: "KuroCat.FocusTotalMinutes")
    }

    private func saveSettings() {
        defaults.set(settings.focusMinutes, forKey: "KuroCat.FocusMinutes")
        defaults.set(settings.breakMinutes, forKey: "KuroCat.FocusBreakMinutes")
        defaults.set(settings.drinkMinutes, forKey: "KuroCat.DrinkReminderMinutes")
        defaults.set(settings.sitMinutes, forKey: "KuroCat.SitReminderMinutes")
        defaults.set(settings.sound ? 1 : 0, forKey: "KuroCat.FocusSound")
        defaults.set(settings.showTimer ? 1 : 0, forKey: "KuroCat.FocusShowTimer")
    }

    // MARK: - Menu

    private func item(_ kind: MenuKind, _ title: String, _ action: Selector? = nil, value: String = "",
                      tag: Int = 0, on: Bool = false) -> StyledMenuItem {
        let item = StyledMenuItem(title: title, action: action, keyEquivalent: "")
        item.target = self
        item.kind = kind
        item.value = value
        item.tag = tag
        item.state = on ? .on : .off
        return item
    }

    /// The big button at the top of the menu.
    func menuTile() -> NSMenuItem {
        let running = timer.phase != .off
        let tile = item(.tile, running ? "结束专注" : "专注", #selector(toggleSession), on: running)
        tile.icon = .focus
        return tile
    }

    /// One panel, because the styled menu has a single level of submenus.
    func menuItem() -> NSMenuItem {
        let menu = NSMenu()
        menu.autoenablesItems = false
        func addIntervals(_ title: String, _ action: Selector, current: Int) {
            menu.addItem(item(.caption, title, value: current == 0 ? "关闭" : "每 \(current) 分钟"))
            for minutes in Self.intervals {
                menu.addItem(item(.segment, minutes == 0 ? "关" : "\(minutes)", action, tag: minutes, on: minutes == current))
            }
        }
        menu.addItem(item(.caption, status.title, value: status.value))
        switch timer.phase {
        case .off: menu.addItem(item(.row, "开始专注", #selector(toggleSession), value: "\(settings.focusMinutes) 分钟"))
        case .focus: menu.addItem(item(.row, timer.paused ? "继续" : "暂停", #selector(togglePause)))
        case .rest: menu.addItem(item(.row, "跳过休息", #selector(skipBreak)))
        case .ready: break
        }
        if timer.phase != .off { menu.addItem(item(.row, "结束专注", #selector(toggleSession))) }
        menu.addItem(.separator())
        menu.addItem(item(.caption, "每轮时长", value: "专注 \(settings.focusMinutes) 分，休息 \(settings.breakMinutes) 分"))
        for (index, length) in Self.lengths.enumerated() {
            menu.addItem(item(.segment, "\(length.focus) + \(length.rest)", #selector(selectLength(_:)), tag: index,
                              on: settings.focusMinutes == length.focus && settings.breakMinutes == length.rest))
        }
        addIntervals("喝水提醒", #selector(selectDrink(_:)), current: settings.drinkMinutes)
        addIntervals("久坐提醒", #selector(selectSit(_:)), current: settings.sitMinutes)
        menu.addItem(.separator())
        menu.addItem(item(.toggle, "在小猫旁显示剩余时间", #selector(toggleShowTimer), on: settings.showTimer))
        menu.addItem(item(.toggle, "提示音", #selector(toggleSound), on: settings.sound))
        let counting = timer.phase == .focus || timer.phase == .rest
        let parent = item(.row, "专注陪伴", value: counting ? "还剩 \(timer.minutesLeft) 分钟" : "")
        parent.submenu = menu
        return parent
    }

    private var status: (title: String, value: String) {
        let left = "还剩 \(timer.minutesLeft) 分钟"
        switch timer.phase {
        case .focus: return (timer.paused ? "已暂停" : "专注中", left)
        case .rest: return ("休息中", left)
        case .ready: return ("休息结束，动动键盘或鼠标继续", "")
        case .off: return ("今日专注", "\(roundsToday) 轮，\(minutesToday) 分钟")
        }
    }

    @objc func toggleSession() {
        if timer.phase == .off {
            timer.start(settings, now: Self.clock())
            beginRound(now: Self.clock())
        } else {
            timer.stop()
            endNap()
            bubble = nil
        }
        physics.quietCompanion = timer.focusing
    }

    @objc private func togglePause() {
        timer.togglePause()
        physics.quietCompanion = timer.focusing
    }

    @objc private func skipBreak() {
        timer.skipBreak(settings, now: Self.clock())
        beginRound(now: Self.clock())
        physics.quietCompanion = timer.focusing
    }

    /// A round that is already running keeps its length; the next one uses the new choice.
    @objc private func selectLength(_ sender: NSMenuItem) {
        guard Self.lengths.indices.contains(sender.tag) else { return }
        settings.focusMinutes = Self.lengths[sender.tag].focus
        settings.breakMinutes = Self.lengths[sender.tag].rest
        saveSettings()
    }

    @objc private func selectDrink(_ sender: NSMenuItem) {
        settings.drinkMinutes = sender.tag
        timer.restartDrink()
        saveSettings()
    }

    @objc private func selectSit(_ sender: NSMenuItem) {
        settings.sitMinutes = sender.tag
        timer.restartSit()
        saveSettings()
    }

    @objc private func toggleShowTimer() {
        settings.showTimer.toggle()
        saveSettings()
    }

    @objc private func toggleSound() {
        settings.sound.toggle()
        saveSettings()
    }

    // MARK: - Drawing (over the finished cat, in the same flipped 360 x 320 canvas units)

    func draw(in ctx: CGContext, theme: UiTheme, now: TimeInterval = FocusCompanion.clock()) {
        ctx.saveGState()
        NSGraphicsContext.saveGraphicsState()
        NSGraphicsContext.current = NSGraphicsContext(cgContext: ctx, flipped: true)
        if let bubble, now < bubble.until {
            let opacity = min(1, max(0, min((now - bubble.from) / 0.18, (bubble.until - now) / 0.35)))
            ctx.setAlpha(opacity)
            drawBubble(in: ctx, bubble.notice, theme)
        } else if settings.showTimer && (timer.phase == .focus || timer.phase == .rest) {
            drawCountdown(in: ctx, theme)
        }
        NSGraphicsContext.restoreGraphicsState()
        ctx.restoreGState()
    }

    /// Next to a small cat the bubble and the countdown keep their full size, so they stay readable.
    private static func keepSize(_ ctx: CGContext, around point: CGPoint, largest: CGFloat) {
        let grow = min(max(1, largest), max(1, 1 / CatSettings.shared.scale))
        ctx.translateBy(x: point.x, y: point.y)
        ctx.scaleBy(x: grow, y: grow)
        ctx.translateBy(x: -point.x, y: -point.y)
    }

    /// The same outline as the key bubbles.
    private static func outline(_ theme: UiTheme) -> NSColor { theme.christmas ? theme.capEdge : UiTheme.hex(0x26262B) }

    private static func text(_ string: String, size: CGFloat, weight: NSFont.Weight, color: NSColor) -> NSAttributedString {
        NSAttributedString(string: string, attributes: [.font: NSFont.systemFont(ofSize: size, weight: weight), .foregroundColor: color])
    }

    private func drawBubble(in ctx: CGContext, _ notice: Notice, _ theme: UiTheme) {
        let title = Self.text(notice.title, size: 12, weight: .bold, color: theme.capInk)
        let detail = Self.text(notice.detail, size: 10.5, weight: .regular, color: UiTheme.mix(theme.cap, theme.capInk, 0.68))
        let titleSize = title.size(), detailSize = detail.size()
        let width = max(titleSize.width, detailSize.width) + 22
        let centre = CatPhysics.seatAnchor.x
        Self.keepSize(ctx, around: CGPoint(x: centre, y: 4), largest: 336 / width)
        let box = CGRect(x: centre - width / 2, y: 4, width: width, height: 38)
        ctx.addPath(CGPath(roundedRect: box, cornerWidth: 9, cornerHeight: 9, transform: nil))
        ctx.setStrokeColor(Self.outline(theme).cgColor)
        ctx.setLineWidth(1.45)
        ctx.strokePath()
        ctx.addPath(CGPath(roundedRect: box, cornerWidth: 9, cornerHeight: 9, transform: nil))
        ctx.setFillColor(theme.cap.cgColor)
        ctx.fillPath()
        let tail = [CGPoint(x: centre - 6, y: box.maxY), CGPoint(x: centre, y: box.maxY + 7), CGPoint(x: centre + 6, y: box.maxY)]
        ctx.addLines(between: tail)
        ctx.fillPath()
        ctx.addLines(between: tail)
        ctx.strokePath()
        title.draw(at: CGPoint(x: centre - titleSize.width / 2, y: box.minY + 11.5 - titleSize.height / 2))
        detail.draw(at: CGPoint(x: centre - detailSize.width / 2, y: box.minY + 27 - detailSize.height / 2))
    }

    /// A ring that empties as time passes, with whole minutes so nothing ticks in the corner of your eye.
    private func drawCountdown(in ctx: CGContext, _ theme: UiTheme) {
        let strength: CGFloat = timer.paused ? 0.5 : 1 // paler while paused; the paper stays solid
        func tint(_ color: NSColor) -> NSColor { UiTheme.mix(theme.cap, color, strength) }
        let box = CGRect(x: 250, y: 46, width: 58, height: 22)
        Self.keepSize(ctx, around: CGPoint(x: box.minX + 12, y: box.minY), largest: 2)
        let shape = CGPath(roundedRect: box, cornerWidth: 11, cornerHeight: 11, transform: nil)
        ctx.addPath(shape)
        ctx.setFillColor(theme.cap.cgColor)
        ctx.fillPath()
        ctx.addPath(shape)
        ctx.setStrokeColor(tint(Self.outline(theme)).cgColor)
        ctx.setLineWidth(1.2)
        ctx.strokePath()
        let centre = CGPoint(x: box.minX + 11.5, y: box.midY)
        ctx.setLineWidth(2.6)
        ctx.setStrokeColor(tint(UiTheme.mix(theme.cap, theme.capEdge, 0.7)).cgColor)
        ctx.strokeEllipse(in: CGRect(x: centre.x - 5.5, y: centre.y - 5.5, width: 11, height: 11))
        // The canvas is flipped, so an increasing angle runs clockwise on screen.
        ctx.addArc(center: centre, radius: 5.5, startAngle: -.pi / 2,
                   endAngle: -.pi / 2 + 2 * .pi * CGFloat(timer.fraction), clockwise: false)
        ctx.setStrokeColor(tint(timer.phase == .focus ? theme.lit : UiTheme.mix(theme.cap, theme.capInk, 0.45)).cgColor)
        ctx.strokePath()
        let label = Self.text("\(timer.minutesLeft) 分", size: 10.5, weight: .bold, color: tint(theme.capInk))
        let size = label.size()
        label.draw(at: CGPoint(x: box.minX + 17 + (box.width - 19 - size.width) / 2, y: box.midY - size.height / 2))
    }
}
