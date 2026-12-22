import Foundation
import AppKit
import QuartzCore

final class AppDelegate: NSObject, NSApplicationDelegate {
    private var statusItem: NSStatusItem!
    private var overlayWindow: OverlayWindow!
    private var focus: FocusCompanion!
    private var renderTimer: Timer?
    private var lastFrameTime: CFTimeInterval = CACurrentMediaTime()
    private var observedKeyActivity: CFTimeInterval = 0
    private var observedMouseActivity: CFTimeInterval = 0
    private var isPetVisible = true
    private let audio = SystemAudio()
    private let deskDetection = DeskDetection()
    private var nextDeskCheck: CFTimeInterval = 0
    private var nextClockCheck: CFTimeInterval = 0
    private var renderRunning = true
    private var automaticTablet = false
    private var showAudioFailure = false
    private var isHandingOverToNewerCopy = false

    // Affection, achievements and typing reports.
    private lazy var progress = ProgressTracker.load(todayKeys: InputEngine.shared.totalKeystrokesToday,
                                                     petCount: overlayWindow.catView.physics.totalPetSessions)
    private let reportWindow = ReportWindow()
    private var observedPets = 0
    private var noticeAge: CGFloat = 0
    private var nextProgressCheck: CFTimeInterval = 0
    private var nextProgressSave: CFTimeInterval = 0

    private let currentAppVersion = Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as! String

    func applicationDidFinishLaunching(_ notification: Notification) {
        NSApp.setActivationPolicy(.accessory)
        if resolveDuplicateRunningCopies() { return }

        overlayWindow = OverlayWindow()
        overlayWindow.orderFrontRegardless()

        let catView = overlayWindow.catView
        catView.onRequestPermission = { [weak self] in
            self?.openInputMonitoringSettings()
        }
        catView.onRightClickMenu = { [weak self] _ in self?.showMenu(at: NSEvent.mouseLocation) }
        catView.onAction = { [weak self] action in self?.perform(action) }
        catView.onWake = { [weak self] in
            guard let self else { return }
            self.stopMusic()
            self.overlayWindow.catView.physics.wake()
        }
        catView.onBowlTaken = { [weak self] in self?.stopMusic() }
        catView.physics.onAutoMusic = { [weak self] in self?.startMusic(manual: false) == true }
        catView.physics.onAutoWake = { [weak self] in self?.audio.stop() }
        audio.onFailure = { [weak self] in
            guard let self else { return }
            if self.showAudioFailure {
                self.stopMusic()
                self.showInfoAlert(title: "系统音频无法使用", message: "请在系统设置中允许 SachiCat 录制屏幕与系统音频，再点一次听音乐。")
            } else {
                self.overlayWindow.catView.physics.sleepAfterMusicError()
            }
        }
        updateDeskMode()
        observedPets = catView.physics.totalPetSessions
        syncProgress() // loads the counts before the first key can arrive
        focus = FocusCompanion(physics: catView.physics)
        catView.drawOverlay = { [weak self] ctx in
            guard let self else { return }
            self.focus.draw(in: ctx, theme: UiTheme.forOutfit(self.overlayWindow.catView.physics.outfit))
        }
        focus.onNotice = { [weak self] notice in
            guard let self, !self.isPetVisible else { return }
            self.showInMenuBar("\(notice.title)，\(notice.detail)")
        }
        focus.begin()

        // Wire dual-layer InputEngine -> CatPhysics
        let engine = InputEngine.shared
        engine.onKeyDown = { [weak self] key in
            DispatchQueue.main.async {
                guard let self else { return }
                let physics = self.overlayWindow.catView.physics
                self.observedKeyActivity = InputEngine.shared.lastKeyActivityTime
                let clock = DayNumber.now()
                self.progress.addKey(day: clock.serial, hour: clock.hour, at: CACurrentMediaTime()) // the count, not the key
                if CACurrentMediaTime() >= self.nextProgressCheck { self.syncProgress() } // also while the cat is hidden
                physics.resumeFromInput(self.observedKeyActivity)
                physics.triggerKeyDown(key)
                self.wakeRenderLoopToActive()
            }
        }
        engine.onMouseClick = { [weak self] button, isDown in
            DispatchQueue.main.async {
                guard let self else { return }
                let view = self.overlayWindow.catView
                self.observedMouseActivity = InputEngine.shared.lastMouseMoveTime
                if isDown && !view.pointerOnPet {
                    view.physics.resumeFromInput(InputEngine.shared.lastMouseClickTime)
                }
                view.physics.triggerMouseClick(button: button, isDown: isDown)
                self.wakeRenderLoopToActive()
            }
        }
        engine.start()

        setupStatusItem()
        if isAutoStartEnabled() {
            // Keep LaunchAgent path updated if user moved SachiCat.app into /Applications
            _ = setAutoStartEnabled(true)
        }
        startRenderLoop()

    }

    func applicationWillTerminate(_ notification: Notification) {
        // Quitting during launch because a newer copy is running: leave its stats alone.
        if isHandingOverToNewerCopy { return }
        renderTimer?.invalidate()
        audio.stop()
        InputEngine.shared.flushStats()
        syncProgress(force: true)
        InputEngine.shared.stop()
    }

    // MARK: - One SachiCat at a time (newest copy wins)

    /// Users often download a new SachiCat.app while an older copy is still running (or is started
    /// by the login item from another folder). That old process kept running and kept announcing
    /// "new version available" even though they had already updated. Keep only the newest copy:
    /// quit older ones, or hand over to an already-running newer one. Returns true if THIS process quits.
    private func resolveDuplicateRunningCopies() -> Bool {
        guard let bundleID = Bundle.main.bundleIdentifier else { return false }
        let myPID = ProcessInfo.processInfo.processIdentifier
        let myURL = Bundle.main.bundleURL.standardizedFileURL
        let others = NSRunningApplication.runningApplications(withBundleIdentifier: bundleID)
            .filter { $0.processIdentifier != myPID }
        if others.isEmpty { return false }

        for other in others {
            guard let otherURL = other.bundleURL?.standardizedFileURL, otherURL != myURL,
                  let otherVersion = Self.shortVersion(ofAppAt: otherURL) else { continue }
            // Earlier fork releases used a single integer (for example 6).
            if otherVersion.contains("."),
               otherVersion.compare(currentAppVersion, options: .numeric) == .orderedDescending {
                isHandingOverToNewerCopy = true
                _ = other.activate(options: [])
                NSApp.terminate(nil)
                return true
            }
        }
        for other in others {
            // Same path (replaced in place by an update) or an older/equal copy elsewhere.
            if !other.terminate() { _ = other.forceTerminate() }
            DispatchQueue.main.asyncAfter(deadline: .now() + 3.0) {
                if !other.isTerminated { _ = other.forceTerminate() }
            }
        }
        return false
    }

    /// Reads CFBundleShortVersionString straight from disk (Bundle(url:) may return cached info).
    private static func shortVersion(ofAppAt url: URL) -> String? {
        let plistURL = url.appendingPathComponent("Contents/Info.plist")
        guard let dict = NSDictionary(contentsOf: plistURL) as? [String: Any] else { return nil }
        return dict["CFBundleShortVersionString"] as? String
    }

    // MARK: - Adaptive Render Loop

    /// The timer's own interval follows the frame cadence (60 / 30 / 15 fps), so an idle or sleeping
    /// cat does not wake the CPU 60 times a second just to skip frames. A tolerance lets macOS
    /// coalesce our wake-ups with other timers. While the display or the Mac sleeps the loop stops.
    private func startRenderLoop() {
        lastFrameTime = CACurrentMediaTime()
        let center = NSWorkspace.shared.notificationCenter
        for name in [NSWorkspace.screensDidSleepNotification, NSWorkspace.willSleepNotification] {
            center.addObserver(self, selector: #selector(pauseRenderLoop), name: name, object: nil)
        }
        for name in [NSWorkspace.screensDidWakeNotification, NSWorkspace.didWakeNotification] {
            center.addObserver(self, selector: #selector(resumeRenderLoop), name: name, object: nil)
        }
        scheduleRenderTimer(interval: Self.activeFrameInterval)
    }

    private func scheduleRenderTimer(interval: CFTimeInterval) {
        if renderTimer?.isValid == true && renderTimer?.timeInterval == interval { return }
        renderTimer?.invalidate()
        let timer = Timer(timeInterval: interval, repeats: true) { [weak self] _ in self?.renderTick() }
        timer.tolerance = interval * 0.1
        RunLoop.main.add(timer, forMode: .common)
        renderTimer = timer
    }

    @objc private func pauseRenderLoop() {
        renderRunning = false
        renderTimer?.invalidate()
        renderTimer = nil
    }

    @objc private func resumeRenderLoop() {
        guard !renderRunning else { return }
        renderRunning = true
        // Skip the time spent asleep instead of simulating it in one giant step.
        lastFrameTime = CACurrentMediaTime()
        scheduleRenderTimer(interval: Self.activeFrameInterval)
    }

    /// Input arrived: go back to full frame rate right away instead of at the next slow tick.
    private func wakeRenderLoopToActive() {
        guard renderRunning, renderTimer?.timeInterval != Self.activeFrameInterval else { return }
        scheduleRenderTimer(interval: Self.activeFrameInterval)
    }

    private func renderTick() {
        guard isPetVisible, renderRunning else { return }
        let now = CACurrentMediaTime()
        let view = overlayWindow.catView
        let physics = view.physics
        let engine = InputEngine.shared
        let dt = CGFloat(min(now - lastFrameTime, 0.25))
        lastFrameTime = now
        if now >= nextClockCheck {
            nextClockCheck = now + 1
            physics.observeClock(Date())
            syncProgress()
        }
        if now >= nextDeskCheck && CatSettings.shared.deskMode == .automatic {
            nextDeskCheck = now + 0.5
            deskDetection.refresh { [weak self] tablet in self?.automaticTablet = tablet }
        }
        updateDeskMode()
        if physics.listening {
            (physics.soundPlaying, physics.soundPulse) = audio.reading()
        }
        physics.step(dt: dt, windowFrameInScreen: overlayWindow.frame)
        if view.isDragging && CatSettings.shared.coatTheme == .dopeyCat { physics.coastEgg(dt: dt) }
        view.updateHoverAndClickThrough()
        if engine.lastKeyActivityTime > observedKeyActivity {
            observedKeyActivity = engine.lastKeyActivityTime
            physics.resumeFromInput(observedKeyActivity)
        }
        if engine.lastMouseMoveTime > observedMouseActivity {
            observedMouseActivity = engine.lastMouseMoveTime
            if overlayWindow.ignoresMouseEvents {
                physics.resumeFromInput(observedMouseActivity)
            }
        }
        advanceNotice(dt)
        view.needsDisplay = true
        // Same cadence rules as Windows and Linux.
        scheduleRenderTimer(interval: frameInterval(now: now, physics: physics, engine: engine))
    }

    private static let activeFrameInterval: CFTimeInterval = 1.0 / 60.0   // typing, moving the mouse, interacting
    private static let idleFrameInterval: CFTimeInterval = 1.0 / 30.0     // awake but nobody is using the computer
    private static let sleepingFrameInterval: CFTimeInterval = 1.0 / 15.0 // asleep: slow breathing and z's only
    private static let activeInputWindow: CFTimeInterval = 2.0

    private func frameInterval(now: CFTimeInterval, physics: CatPhysics, engine: InputEngine) -> CFTimeInterval {
        let view = overlayWindow.catView
        if view.isDragging || physics.overControl || physics.listening { return Self.activeFrameInterval }
        if now - max(engine.lastKeyActivityTime, engine.lastMouseMoveTime) < Self.activeInputWindow {
            return Self.activeFrameInterval
        }
        return physics.sleepiness > 0.96 ? Self.sleepingFrameInterval : Self.idleFrameInterval
    }

    // MARK: - Affection, Achievements & Reports

    /// Moves new counts into the affection totals and saves them every few seconds.
    private func syncProgress(force: Bool = false) {
        let now = CACurrentMediaTime()
        nextProgressCheck = now + 1
        let pets = overlayWindow.catView.physics.totalPetSessions
        let day = DayNumber.now().serial
        progress.beginDay(day)
        progress.addPets(day: day, count: pets - observedPets)
        observedPets = pets
        progress.update()
        if progress.dirty && (force || now >= nextProgressSave) {
            progress.save()
            nextProgressSave = now + 5
        }
    }

    /// An unlock waits until the cat is neither keeping quiet company nor saying something else.
    private func advanceNotice(_ dt: CGFloat) {
        let view = overlayWindow.catView
        guard !focus.timer.focusing && !focus.speaking, let next = progress.notices.first else {
            view.notice = nil
            return
        }
        noticeAge += dt
        view.notice = (next, noticeAge)
        if noticeAge >= ReportCard.noticeSeconds {
            progress.dismissNotice()
            noticeAge = 0
            view.notice = nil
        }
    }

    /// Affection, reports and the unlocked accessories. Same lines as appendProgressMenu() in windows/src/main.cpp.
    private func addProgressItems(to menu: NSMenu) {
        add(menu, .row, "好感与成就", #selector(showAchievements), value: progress.levelTitle)
        add(menu, .row, "打字日报", #selector(showReport))
        let wear = NSMenu()
        wear.autoenablesItems = false
        for accessory in Accessory.allCases {
            let owned = progress.owns(accessory)
            let rule = owned ? nil : Achievement.all.first { $0.reward == accessory }?.rule
            add(wear, .choice, accessory.title, #selector(selectAccessory(_:)), value: rule ?? "",
                on: CatSettings.shared.accessory == accessory, enabled: owned, tag: accessory.rawValue)
        }
        add(menu, .row, "小配饰", value: CatSettings.shared.accessory.title).submenu = wear
    }

    @objc private func showAchievements() {
        syncProgress()
        reportWindow.show(progress, cat: overlayWindow.catView.physics, page: .achievements)
    }

    @objc private func showReport() {
        syncProgress()
        reportWindow.show(progress, cat: overlayWindow.catView.physics, page: .day)
    }

    @objc private func selectAccessory(_ sender: NSMenuItem) {
        guard let accessory = Accessory(rawValue: sender.tag), progress.owns(accessory) else { return }
        CatSettings.shared.accessory = accessory
        overlayWindow.catView.physics.accessory = accessory
    }

    // MARK: - Menu Bar Icon & Menu

    private func setupStatusItem() {
        statusItem = NSStatusBar.system.statusItem(withLength: NSStatusItem.squareLength)
        if let button = statusItem.button {
            button.image = makeMenuBarCatIcon()
            button.toolTip = "SachiCat 黑猫键盘桌宠"
            button.target = self
            button.action = #selector(statusItemClicked)
            button.sendAction(on: [.leftMouseDown, .rightMouseDown])
        }
    }

    /// The cat is hidden, so its bubble cannot be seen: show the message beside the menu bar icon.
    private func showInMenuBar(_ text: String) {
        guard let button = statusItem.button else { return }
        statusItem.length = NSStatusItem.variableLength
        button.imagePosition = .imageLeading
        button.title = " " + text
        DispatchQueue.main.asyncAfter(deadline: .now() + 15) { [weak self] in
            guard let self, self.statusItem.button?.title == " " + text else { return }
            self.statusItem.button?.title = ""
            self.statusItem.length = NSStatusItem.squareLength
        }
    }

    @objc private func statusItemClicked() {
        guard !CatMenu.justClosed else { return }
        guard let button = statusItem.button, let window = button.window else { return showMenu(at: NSEvent.mouseLocation) }
        let frame = window.convertToScreen(button.convert(button.bounds, to: nil))
        showMenu(at: CGPoint(x: frame.minX, y: frame.minY - 4))
    }

    private func showMenu(at point: CGPoint) {
        CatMenu.show(at: point, theme: {
            UiTheme.forOutfit(CatSettings.shared.holidayOutfits ? Season.outfit(on: Date()) : .none)
        }, build: { [weak self] in self?.buildMenu() ?? NSMenu() })
    }

    /// Appends a line with a look of its own; plain NSMenuItems work too and are drawn as ordinary rows.
    @discardableResult
    private func add(_ menu: NSMenu, _ kind: MenuKind, _ title: String, _ action: Selector? = nil, value: String = "",
                     on: Bool = false, enabled: Bool = true, tag: Int = 0, object: Any? = nil,
                     color: NSColor? = nil, icon: MenuIcon? = nil) -> StyledMenuItem {
        let item = StyledMenuItem(title: title, action: action, keyEquivalent: "")
        item.target = self
        item.kind = kind
        item.value = value
        item.state = on ? .on : .off
        item.isEnabled = enabled
        item.tag = tag
        item.representedObject = object
        item.color = color
        item.icon = icon
        menu.addItem(item)
        return item
    }

    /// What is in the menu; CatMenu draws it. Keep the grouping in step with buildMenu() in windows/src/main.cpp.
    private func buildMenu() -> NSMenu {
        let menu = NSMenu()
        menu.autoenablesItems = false
        let engine = InputEngine.shared
        let settings = CatSettings.shared
        let physics = overlayWindow.catView.physics

        if engine.status == .needsPermission {
            add(menu, .note, "还没有「输入监控」权限，点这里去系统设置开启", #selector(openInputMonitoringSettings))
            add(menu, .row, "授权后重启 SachiCat", #selector(relaunchApp))
        }
        let count = NumberFormatter.localizedString(from: NSNumber(value: engine.totalKeystrokesToday), number: .decimal)
        add(menu, .stats, count, value: "KPM \(engine.currentKPM) · 摸猫 \(physics.totalPetSessions) 次")

        let rest: PetAction = physics.sleeping ? .wake : .sleep
        for action in [PetAction.treat, rest, .music] {
            add(menu, .tile, action.title, #selector(selectPetAction(_:)), on: action == .music && physics.listening,
                enabled: physics.canPerform(action), object: action.rawValue, icon: .action(action))
        }
        menu.addItem(focus.menuTile())
        let modes: [(String, DeskMode)] = [("自动", .automatic), ("键鼠", .keyboard), ("数位板", .tablet), ("摇杆", .arcade)]
        for (title, mode) in modes {
            add(menu, .segment, title, #selector(selectDeskMode(_:)), on: settings.deskMode == mode, tag: mode.rawValue)
        }
        if physics.tabletMode { add(menu, .row, "清空画板", #selector(clearTablet)) }
        menu.addItem(.separator())

        func submenu(_ title: String, _ fill: (NSMenu) -> Void) {
            let sub = NSMenu()
            sub.autoenablesItems = false
            fill(sub)
            add(menu, .row, title).submenu = sub
        }
        menu.addItem(focus.menuItem())
        addProgressItems(to: menu)
        submenu("装扮") { look in
            add(look, .caption, "皮肤")
            for coat in CatCoatTheme.allCases {
                add(look, .choice, coat.rawValue, #selector(selectCoatTheme(_:)), on: settings.coatTheme == coat, object: coat.rawValue)
            }
            add(look, .caption, "键盘配色", value: settings.activeKeyboardTheme.rawValue)
            for theme in KeyboardTheme.allCases {
                let color: Int
                switch theme {
                case .classicMilk: color = 0xF7B329
                case .midnightHacker: color = 0x363840
                case .retroCream: color = 0xE6E0D1
                case .dopeyBlue: color = 0x9AADE9
                }
                add(look, .swatch, theme.rawValue, #selector(selectKeyboardTheme(_:)), on: settings.activeKeyboardTheme == theme,
                    object: theme.rawValue, color: UiTheme.hex(color))
            }
            add(look, .caption, "瞳色", value: settings.eyeTheme.rawValue)
            for eye in EyeColorTheme.allCases {
                add(look, .swatch, eye.rawValue, #selector(selectEyeTheme(_:)), on: settings.eyeTheme == eye,
                    object: eye.rawValue, color: eye.primaryColor)
            }
            add(look, .caption, "尺寸")
            for (title, scale) in [("0.65", 0.65), ("0.85", 0.85), ("1.0", 1.0), ("1.25", 1.25), ("1.5", 1.5)] {
                add(look, .segment, title, #selector(selectScale(_:)), on: abs(Double(settings.scale) - scale) < 0.05,
                    object: NSNumber(value: scale))
            }
            add(look, .toggle, "节日装扮", #selector(toggleHolidayOutfits), on: settings.holidayOutfits)
        }
        submenu("互动和气泡") { play in
            add(play, .toggle, "按键气泡", #selector(toggleKeyBadges), on: settings.showKeyBadges)
            add(play, .toggle, "鼠标点击气泡", #selector(toggleMouseBadges), on: settings.showMouseBadges)
            add(play, .toggle, "键盘字符", #selector(toggleKeyLegends), on: settings.showKeyLegends)
            if settings.coatTheme != .dopeyCat {
                add(play, .toggle, "高速打字彩蛋（左脚和尾巴）", #selector(toggleFootEgg), on: settings.footEasterEgg)
                add(play, .toggle, "摸头和摸背闭眼互动", #selector(togglePetInteraction), on: settings.petInteraction)
            }
            add(play, .toggle, PetAction.doubleClickWake.title, #selector(selectPetAction(_:)), on: settings.doubleClickWake,
                object: PetAction.doubleClickWake.rawValue)
            add(play, .row, "演示打字动画", #selector(runDemoBurst), enabled: physics.usingDesk)
        }
        submenu("窗口和直播") { window in
            add(window, .toggle, "显示控件", #selector(selectPetAction(_:)), on: settings.showControls, object: PetAction.hide.rawValue)
            add(window, .toggle, "全屏游戏和应用上也置顶", #selector(toggleFullScreenOverlay), on: settings.fullScreenOverlay)
            add(window, .toggle, "完全鼠标穿透", #selector(toggleClickThrough), on: settings.fullClickThrough)
            add(window, .caption, "按住 ⌥Option 可临时右键和拖动")
            window.addItem(.separator())
            add(window, .caption, "直播采集")
            add(window, .choice, "透明窗口", #selector(selectCaptureMode(_:)), on: !settings.greenScreenCapture, tag: 0)
            add(window, .choice, "绿幕窗口（色度键）", #selector(selectCaptureMode(_:)), on: settings.greenScreenCapture, tag: 1)
            window.addItem(.separator())
            add(window, .row, "重置位置到右下角", #selector(resetPosition))
        }
        submenu("系统") { system in
            add(system, .toggle, "开机自动启动", #selector(toggleAutoStart), on: isAutoStartEnabled())
            add(system, .row, "重启 SachiCat", #selector(relaunchApp), value: "授权后刷新")
            system.addItem(.separator())
            add(system, .row, "前往 GitHub 检查更新", #selector(openReleasePage), value: "v\(currentAppVersion)")
        }
        menu.addItem(.separator())
        add(menu, .half, isPetVisible ? "隐藏小猫" : "显示小猫", #selector(toggleVisibility))
        add(menu, .half, "退出 SachiCat", #selector(quitApp))
        return menu
    }

    /// Headless picture of the icon bar, bubbles and every menu panel, one PNG per look.
    static func renderInterface(to directory: String) {
        _ = NSApplication.shared
        let delegate = AppDelegate()
        delegate.overlayWindow = OverlayWindow()
        let physics = delegate.overlayWindow.catView.physics
        delegate.focus = FocusCompanion(physics: physics)
        for (i, badge) in [("W", 262.0, 150.0), ("S", 225.0, 205.0), ("A", 292.0, 205.0)].enumerated() {
            physics.floatingKeycaps.append(FloatingKeycap(id: i, label: badge.0, position: CGPoint(x: badge.1, y: badge.2),
                                                          velocity: .zero, age: 0.3, rotation: 0))
        }
        for (name, outfit) in [("christmas", Season.Outfit.santaHat), ("everyday", Season.Outfit.none)] {
            physics.outfit = outfit
            let theme = UiTheme.forOutfit(outfit), menu = delegate.buildMenu()
            let size = CGSize(width: 1000, height: 1020), scale: CGFloat = 2
            guard let ctx = CGContext(data: nil, width: Int(size.width * scale), height: Int(size.height * scale), bitsPerComponent: 8,
                                      bytesPerRow: 0, space: CGColorSpaceCreateDeviceRGB(),
                                      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else { continue }
            ctx.translateBy(x: 0, y: size.height * scale)
            ctx.scaleBy(x: scale, y: -scale)
            ctx.setFillColor(UiTheme.hex(0xBAC4C2).cgColor)
            ctx.fill(CGRect(origin: .zero, size: size))
            NSGraphicsContext.current = NSGraphicsContext(cgContext: ctx, flipped: true)
            func panel(_ menu: NSMenu, main: Bool, x: CGFloat, y: CGFloat) -> CGFloat {
                let layout = MenuPanelLayout(menu: menu, main: main, theme: theme)
                ctx.saveGState()
                ctx.translateBy(x: x, y: y)
                layout.draw(in: ctx, hover: nil, pressed: nil, openSub: nil)
                ctx.restoreGState()
                return y + layout.size.height + 30
            }
            _ = panel(menu, main: true, x: 24, y: 24)
            var next: [CGFloat] = [24, 24]
            for (i, sub) in menu.items.compactMap(\.submenu).enumerated() {
                let column = i < 2 ? 0 : 1
                next[column] = panel(sub, main: false, x: 350 + CGFloat(column) * 316, y: next[column])
            }
            ctx.saveGState()
            ctx.translateBy(x: -10, y: 560)
            CatRenderer.draw(in: ctx, physics: physics, showPermissionPill: false)
            CatRenderer.drawControls(in: ctx, physics: physics, mode: .automatic, hover: .sleep, held: nil, showTip: true)
            ctx.restoreGState()
            guard let image = ctx.makeImage() else { continue }
            let url = URL(fileURLWithPath: directory).appendingPathComponent("ui-\(name).png")
            try? NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:])?.write(to: url)
        }
    }

    // MARK: - Actions

    @objc private func selectPetAction(_ sender: NSMenuItem) {
        guard let raw = sender.representedObject as? Int, let action = PetAction(rawValue: raw) else { return }
        perform(action)
    }

    private func perform(_ action: PetAction) {
        let physics = overlayWindow.catView.physics
        guard physics.canPerform(action) else { return }
        if action == .music {
            if physics.listening { stopMusic() } else { _ = startMusic(manual: true) }
            return
        }
        if physics.listening && action != .doubleClickWake { stopMusic() }
        switch action {
        case .treat:
            physics.offerTreat()
            progress.addTreat(day: DayNumber.now().serial) // the hourly meals do not count
        case .sleep: physics.sleep()
        case .wake: physics.wake()
        case .doubleClickWake:
            CatSettings.shared.doubleClickWake.toggle()
            observedKeyActivity = InputEngine.shared.lastKeyActivityTime
            observedMouseActivity = InputEngine.shared.lastMouseMoveTime
        case .mode:
            CatSettings.shared.deskMode = CatSettings.shared.deskMode.next
            if CatSettings.shared.deskMode == .arcade && physics.sleeping { physics.wake() }
            updateDeskMode()
        case .keyBubbles: CatSettings.shared.showKeyBadges.toggle()
        case .mouseBubbles: CatSettings.shared.showMouseBadges.toggle()
        case .hide: overlayWindow.toggleControls()
        case .music: break
        }
    }

    @objc private func selectDeskMode(_ sender: NSMenuItem) {
        guard let mode = DeskMode(rawValue: sender.tag) else { return }
        let physics = overlayWindow.catView.physics
        if physics.listening { stopMusic() }
        if mode == .arcade && physics.sleeping { physics.wake() }
        CatSettings.shared.deskMode = mode
        updateDeskMode()
    }

    @objc private func clearTablet() {
        overlayWindow.catView.physics.clearTablet()
    }

    private func updateDeskMode() {
        let physics = overlayWindow.catView.physics
        let mode = CatSettings.shared.deskMode
        let tablet = mode == .tablet || (mode == .automatic && automaticTablet)
        if physics.usingDesk && physics.tabletMode != tablet {
            physics.tabletMode = tablet
            physics.clearTablet()
        }
    }

    private func startMusic(manual: Bool) -> Bool {
        showAudioFailure = manual
        guard audio.start(requestPermission: manual) else {
            if manual {
                showInfoAlert(title: "听音乐需要系统音频权限", message: "请在系统设置中允许 SachiCat 录制屏幕与系统音频，再点一次听音乐。")
            }
            return false
        }
        overlayWindow.catView.physics.listen(true)
        return true
    }

    private func stopMusic() {
        audio.stop()
        overlayWindow.catView.physics.listen(false)
    }

    @objc private func openInputMonitoringSettings() {
        InputEngine.shared.requestPermissionsAndOpenSettings()
    }

    @objc private func toggleVisibility() {
        isPetVisible.toggle()
        if isPetVisible {
            overlayWindow.orderFrontRegardless()
        } else {
            if overlayWindow.catView.physics.listening { stopMusic() }
            overlayWindow.orderOut(nil)
        }
    }

    @objc private func toggleClickThrough() {
        CatSettings.shared.fullClickThrough.toggle()
    }

    @objc private func selectCaptureMode(_ sender: NSMenuItem) {
        CatSettings.shared.greenScreenCapture = sender.tag == 1
        overlayWindow.applyCaptureMode()
    }

    @objc private func toggleFullScreenOverlay() {
        CatSettings.shared.fullScreenOverlay.toggle()
        overlayWindow.applyWindowLevelAndBehavior()
    }

    // MARK: - Launch at Login (macOS LaunchAgent — works reliably for signed & ad-hoc builds)

    private var launchAgentURL: URL {
        let dir = FileManager.default.homeDirectoryForCurrentUser
            .appendingPathComponent("Library/LaunchAgents", isDirectory: true)
        return dir.appendingPathComponent("com.catopia.kurocat.macos.plist")
    }

    private func isAutoStartEnabled() -> Bool {
        FileManager.default.fileExists(atPath: launchAgentURL.path)
    }

    @discardableResult
    private func setAutoStartEnabled(_ enable: Bool) -> Bool {
        let fm = FileManager.default
        let url = launchAgentURL
        if enable {
            do {
                try fm.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
                let appPath = Bundle.main.bundlePath
                let plist: [String: Any] = [
                    "Label": "com.catopia.kurocat.macos",
                    "ProgramArguments": ["/usr/bin/open", "-a", appPath],
                    "RunAtLoad": true,
                    "KeepAlive": false
                ]
                let data = try PropertyListSerialization.data(fromPropertyList: plist, format: .xml, options: 0)
                try data.write(to: url, options: .atomic)
                return true
            } catch {
                return false
            }
        } else {
            do {
                if fm.fileExists(atPath: url.path) {
                    try fm.removeItem(at: url)
                }
                return true
            } catch {
                return false
            }
        }
    }

    @objc private func toggleAutoStart() {
        _ = setAutoStartEnabled(!isAutoStartEnabled())
    }

    @objc private func toggleKeyBadges() {
        perform(.keyBubbles)
    }

    @objc private func toggleMouseBadges() {
        perform(.mouseBubbles)
    }

    @objc private func toggleKeyLegends() {
        CatSettings.shared.showKeyLegends.toggle()
    }

    @objc private func toggleFootEgg() {
        CatSettings.shared.footEasterEgg.toggle()
    }

    @objc private func togglePetInteraction() {
        CatSettings.shared.petInteraction.toggle()
    }

    @objc private func toggleHolidayOutfits() {
        CatSettings.shared.holidayOutfits.toggle()
        nextClockCheck = 0 // dress or undress on the next frame
    }

    @objc private func selectScale(_ sender: NSMenuItem) {
        guard let num = sender.representedObject as? NSNumber else { return }
        overlayWindow.applyScale(CGFloat(num.doubleValue))
    }

    @objc private func selectCoatTheme(_ sender: NSMenuItem) {
        guard let raw = sender.representedObject as? String,
              let coat = CatCoatTheme(rawValue: raw) else { return }
        CatSettings.shared.coatTheme = coat
        // Auto-pair signature eye color (still freely overridable via 瞳色切换!)
        switch coat {
        case .classicBlack:
            CatSettings.shared.eyeTheme = .neonChartreuse
        case .siamese:
            CatSettings.shared.eyeTheme = .siameseBlue
        case .shorthair, .orangeWhite:
            CatSettings.shared.eyeTheme = .softAmber
        case .dopeyCat:
            if overlayWindow.catView.physics.listening { stopMusic() }
            overlayWindow.catView.physics.enterDopeySkin()
        case .orcaCat:
            CatSettings.shared.eyeTheme = .referenceHazel
        }
        statusItem.button?.image = makeMenuBarCatIcon()
    }

    @objc private func selectKeyboardTheme(_ sender: NSMenuItem) {
        guard let raw = sender.representedObject as? String,
              let theme = KeyboardTheme(rawValue: raw) else { return }
        CatSettings.shared.activeKeyboardTheme = theme
    }

    @objc private func selectEyeTheme(_ sender: NSMenuItem) {
        guard let raw = sender.representedObject as? String,
              let theme = EyeColorTheme(rawValue: raw) else { return }
        CatSettings.shared.eyeTheme = theme
        statusItem.button?.image = makeMenuBarCatIcon()
    }

    @objc private func resetPosition() {
        overlayWindow.resetPosition()
    }

    @objc private func runDemoBurst() {
        let keys: [PhysicalKey] = [.w, .a, .s, .d, .f, .j, .o, .e, .space, .leftShift]
        for (idx, k) in keys.enumerated() {
            DispatchQueue.main.asyncAfter(deadline: .now() + Double(idx) * 0.13) { [weak self] in
                self?.overlayWindow.catView.physics.triggerKeyDown(k)
            }
        }
    }

    @objc private func relaunchApp() {
        let bundleURL = Bundle.main.bundleURL
        let config = NSWorkspace.OpenConfiguration()
        config.createsNewApplicationInstance = true
        NSWorkspace.shared.openApplication(at: bundleURL, configuration: config) { _, _ in
            DispatchQueue.main.async {
                NSApp.terminate(nil)
            }
        }
    }

    @objc private func quitApp() {
        NSApp.terminate(nil)
    }

    // MARK: - macOS release updates

    @objc private func openReleasePage() {
        if !NSWorkspace.shared.open(URL(string: "https://github.com/catopia-meow/SachiCat/releases")!) {
            showInfoAlert(title: "检查更新", message: "无法打开 GitHub 发布页。")
        }
    }

    private func showInfoAlert(title: String, message: String) {
        NSApp.activate(ignoringOtherApps: true)
        let alert = NSAlert()
        alert.alertStyle = .informational
        alert.messageText = title
        alert.informativeText = message
        alert.addButton(withTitle: "好")
        alert.runModal()
    }

    private func makeMenuBarCatIcon() -> NSImage {
        let coat = CatSettings.shared.coatTheme
        let eyes = CatSettings.shared.eyeTheme
        return NSImage(size: NSSize(width: 18, height: 18), flipped: true) { _ in
            guard let ctx = NSGraphicsContext.current?.cgContext else { return false }
            ctx.saveGState()
            ctx.translateBy(x: 9, y: 10)
            ctx.scaleBy(x: 0.175, y: 0.175)
            CatRenderer.drawPortrait(in: ctx, coat: coat, eyes: eyes)
            ctx.restoreGState()
            return true
        }
    }
}
