import AppKit

/// How a line of the styled menu looks. Plain NSMenuItems are drawn as ordinary rows.
enum MenuKind {
    case row      // plain line; an open eye shows when its state is on
    case toggle   // on/off line that leaves the menu open
    case choice   // one of several lines, leaves the menu open
    case caption  // small heading, `value` is shown on the right
    case note     // warning line
    case stats    // today's count, `value` holds the rest
    case tile     // big keycap button, neighbours share one line
    case segment  // one part of a segmented button, neighbours share one line
    case swatch   // colour chip
    case half     // two lines side by side
}

enum MenuIcon { case action(PetAction), focus }

final class StyledMenuItem: NSMenuItem {
    var kind = MenuKind.row
    var value = ""
    var color: NSColor?
    var icon: MenuIcon?
}

/// One panel of the menu: which items it has, where they sit and how they are drawn.
/// Keep the look in step with windows/src/CatMenu.hpp.
struct MenuPanelLayout {
    static let margin: CGFloat = 22 // room for the shadow and the snow

    struct Entry {
        let item: NSMenuItem
        let kind: MenuKind
        var box = CGRect.zero // relative to the panel, y down
        var value: String { (item as? StyledMenuItem)?.value ?? "" }
        var on: Bool { item.state == .on }
        var clickable: Bool {
            !item.isSeparatorItem && item.isEnabled && kind != .caption && kind != .stats && (kind != .note || item.action != nil)
        }
        var staysOpen: Bool { kind == .toggle || kind == .choice || kind == .segment || kind == .swatch }
    }

    let main: Bool
    let theme: UiTheme
    private(set) var entries: [Entry] = []
    private(set) var size = CGSize.zero

    init(menu: NSMenu, main: Bool, theme: UiTheme) {
        self.main = main
        self.theme = theme
        let items = menu.items
        for (i, item) in items.enumerated() {
            // Two separators in a row, or one at either end, would leave an odd gap.
            if item.isSeparatorItem && (entries.last?.item.isSeparatorItem ?? true || i == items.count - 1) { continue }
            entries.append(Entry(item: item, kind: (item as? StyledMenuItem)?.kind ?? .row))
        }
        arrange()
    }

    private mutating func arrange() {
        let width: CGFloat = main ? 300 : 286
        var y: CGFloat = main && theme.christmas ? 40 : 12
        var i = 0
        while i < entries.count {
            if entries[i].item.isSeparatorItem {
                entries[i].box = CGRect(x: 14, y: y + 6, width: width - 28, height: 1)
                y += 13
                i += 1
                continue
            }
            let kind = entries[i].kind
            func run(_ limit: Int) -> Int {
                var n = 1
                while n < limit, i + n < entries.count, entries[i + n].kind == kind, !entries[i + n].item.isSeparatorItem { n += 1 }
                return n
            }
            var count = 1
            switch kind {
            case .tile:
                count = run(4)
                let gap: CGFloat = 8, w = (width - 28 - gap * CGFloat(count - 1)) / CGFloat(count)
                for k in 0..<count { entries[i + k].box = CGRect(x: 14 + CGFloat(k) * (w + gap), y: y, width: w, height: 68) }
                y += 78
            case .segment:
                count = run(5)
                let w = (width - 34) / CGFloat(count)
                for k in 0..<count { entries[i + k].box = CGRect(x: 17 + CGFloat(k) * w, y: y + 3, width: w, height: 30) }
                y += 42
            case .swatch:
                count = run(7)
                for k in 0..<count { entries[i + k].box = CGRect(x: 18 + CGFloat(k) * 37, y: y + 3, width: 28, height: 28) }
                y += 40
            case .half:
                count = run(2)
                let w = (width - 12) / CGFloat(count)
                for k in 0..<count { entries[i + k].box = CGRect(x: 6 + CGFloat(k) * w, y: y, width: w, height: 36) }
                y += 36
            case .stats: entries[i].box = CGRect(x: 18, y: y, width: width - 36, height: 32); y += 42
            case .caption: entries[i].box = CGRect(x: 18, y: y + 6, width: width - 36, height: 20); y += 28
            case .note: entries[i].box = CGRect(x: 14, y: y, width: width - 28, height: 40); y += 48
            case .row, .toggle, .choice: entries[i].box = CGRect(x: 6, y: y, width: width - 12, height: 35); y += 35
            }
            i += count
        }
        size = CGSize(width: width, height: y + 10)
    }

    func hit(_ p: CGPoint) -> Int? {
        entries.firstIndex { $0.clickable && $0.box.contains(p) }
    }

    /// The current NSGraphicsContext must be a flipped one around `ctx`.
    func draw(in ctx: CGContext, hover: Int?, pressed: Int?, openSub: Int?) {
        let t = theme, width = size.width, height = size.height
        for i in stride(from: CGFloat(14), to: 0, by: -1) {
            UiTheme.fillRound(ctx, UiTheme.hex(0x101414, 5.0 / 255),
                              CGRect(x: -i, y: 6 - i, width: width + i * 2, height: height + i * 2), 16 + i)
        }
        UiTheme.fillRound(ctx, t.panel, CGRect(origin: .zero, size: size), 16)
        // A hairline keeps the dark panel visible on a dark desktop.
        ctx.setStrokeColor(t.line.cgColor)
        ctx.setLineWidth(1)
        ctx.addPath(CGPath(roundedRect: CGRect(x: 0.5, y: 0.5, width: width - 1, height: height - 1),
                           cornerWidth: 15.5, cornerHeight: 15.5, transform: nil))
        ctx.strokePath()
        if main && t.christmas {
            UiTheme.drawLights(ctx, x: 6, y: 9, width: width - 12, loops: 4)
            UiTheme.drawSnow(ctx, x: -2, y: -8, width: width + 4, size: 1)
        }

        for (i, entry) in entries.enumerated() {
            let b = entry.box, item = entry.item
            let hot = i == hover && entry.clickable
            let ink = item.isEnabled ? t.text : UiTheme.mix(t.panel, t.text, 0.42)
            if item.isSeparatorItem {
                UiTheme.fillRound(ctx, t.line, b, 0.5)
                continue
            }
            switch entry.kind {
            case .stats:
                let w = UiTheme.textWidth(item.title, size: 22, weight: .bold)
                UiTheme.drawText(item.title, size: 22, weight: .bold, color: t.accent, in: CGRect(x: b.minX, y: b.minY, width: w + 6, height: b.height))
                UiTheme.drawText("今日击键", size: 13, color: t.text, in: CGRect(x: b.minX + w + 7, y: b.minY + 3, width: 60, height: b.height))
                UiTheme.drawText(entry.value, size: 12, color: t.subtext,
                                 in: CGRect(x: b.minX + w + 68, y: b.minY + 3, width: max(0, b.width - w - 68), height: b.height), align: .right)
            case .caption:
                UiTheme.drawText(item.title, size: 12, color: t.subtext, in: b)
                UiTheme.drawText(entry.value, size: 12, color: t.text, in: b, align: .right)
            case .note:
                UiTheme.fillRound(ctx, hot ? t.line : t.raised, b, 10)
                UiTheme.drawText(item.title, size: 12, color: t.accent, in: b.insetBy(dx: 12, dy: 3), wrap: true)
            case .tile:
                let down = hot && i == pressed
                let face = CGRect(x: b.minX, y: b.minY + (down ? 2 : 0), width: b.width, height: 44)
                var color = item.isEnabled ? t.cap : UiTheme.mix(t.cap, t.panel, 0.5)
                if hot { color = UiTheme.mix(color, t.accent, 0.34) }
                if !down {
                    UiTheme.fillRound(ctx, item.isEnabled ? t.capEdge : UiTheme.mix(t.capEdge, t.panel, 0.5), face.offsetBy(dx: 0, dy: 3), 11)
                }
                UiTheme.fillRound(ctx, color, face, 11)
                if entry.on { UiTheme.fillRound(ctx, t.lit, CGRect(x: face.midX - 10, y: face.minY + 37.5, width: 20, height: 3), 1.5) }
                let center = CGPoint(x: face.midX, y: face.minY + (entry.on ? 20.5 : 22))
                let iconInk = item.isEnabled ? t.capInk : UiTheme.mix(t.capInk, color, 0.5)
                switch (item as? StyledMenuItem)?.icon {
                case .action(let action)?:
                    CatRenderer.drawActionIcon(in: ctx, action, mode: .automatic, center: center, size: 23, color: iconInk, enabled: item.isEnabled)
                case .focus?:
                    CatRenderer.drawSymbol(in: ctx, "timer", center: center, size: 23, color: iconInk)
                case nil: break
                }
                UiTheme.drawText(item.title, size: 12, color: ink, in: CGRect(x: b.minX - 4, y: b.minY + 50, width: b.width + 8, height: 18), align: .center)
            case .segment:
                let first = i == 0 || entries[i - 1].kind != .segment || entries[i - 1].box.minY != b.minY
                if first { UiTheme.fillRound(ctx, t.raised, CGRect(x: 14, y: b.minY - 3, width: width - 28, height: b.height + 6), 11) }
                if entry.on { UiTheme.fillRound(ctx, t.cap, b, 8) } else if hot { UiTheme.fillRound(ctx, t.line, b, 8) }
                UiTheme.drawText(item.title, size: 13, color: entry.on ? t.capInk : ink, in: b, align: .center)
            case .swatch:
                if entry.on || hot {
                    UiTheme.fillRound(ctx, entry.on ? t.accent : t.subtext, b.insetBy(dx: -4, dy: -4), 12)
                    UiTheme.fillRound(ctx, t.panel, b.insetBy(dx: -2, dy: -2), 10)
                } else {
                    UiTheme.fillRound(ctx, t.line, b.insetBy(dx: -1, dy: -1), 9.5)
                }
                UiTheme.fillRound(ctx, (item as? StyledMenuItem)?.color ?? t.cap, b, 8.5)
            case .row, .toggle, .choice, .half:
                if hot || i == openSub { UiTheme.fillRound(ctx, t.hover, b, 9) }
                let right = entry.kind == .half && b.minX > 10
                var inner = b.insetBy(dx: 12, dy: 0)
                if item.submenu != nil {
                    let x = b.maxX - 16, y = b.midY
                    ctx.saveGState()
                    ctx.setStrokeColor(t.subtext.cgColor)
                    ctx.setLineWidth(1.6)
                    ctx.setLineCap(.round)
                    ctx.setLineJoin(.round)
                    ctx.move(to: CGPoint(x: x - 2, y: y - 4.2))
                    ctx.addLine(to: CGPoint(x: x + 2.2, y: y))
                    ctx.addLine(to: CGPoint(x: x - 2, y: y + 4.2))
                    ctx.strokePath()
                    ctx.restoreGState()
                    inner.size.width -= 14
                } else if entry.on || entry.kind == .toggle {
                    t.drawEye(ctx, at: CGPoint(x: b.maxX - 22, y: b.midY), open: entry.on)
                    inner.size.width -= 28
                }
                if !entry.value.isEmpty {
                    let w = UiTheme.textWidth(entry.value, size: 12) + 4
                    UiTheme.drawText(entry.value, size: 12, color: t.subtext, in: CGRect(x: inner.maxX - w, y: inner.minY, width: w, height: inner.height), align: .right)
                    inner.size.width -= w + 6
                }
                UiTheme.drawText(item.title, size: 14, color: right ? t.subtext : ink, in: inner, align: right ? .right : .left)
            }
        }
    }
}

/// Shows the styled menu. Unlike NSMenu it does not block: the cat keeps moving underneath.
final class CatMenu {
    private(set) static var current: CatMenu?
    private static var lastClosed: TimeInterval = 0

    /// A click on the menu-bar icon while the menu is open closes it first; that same click should not reopen it.
    static var justClosed: Bool { ProcessInfo.processInfo.systemUptime - lastClosed < 0.25 }

    private final class Panel: NSPanel {
        let takesKeys: Bool
        init(takesKeys: Bool) {
            self.takesKeys = takesKeys
            super.init(contentRect: .zero, styleMask: [.borderless, .nonactivatingPanel], backing: .buffered, defer: false)
            isOpaque = false
            backgroundColor = .clear
            hasShadow = false
            level = .popUpMenu
            hidesOnDeactivate = false
            isReleasedWhenClosed = false
            collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary, .ignoresCycle]
        }
        override var canBecomeKey: Bool { takesKeys }
    }

    private final class PanelView: NSView {
        weak var owner: CatMenu?
        let level: Int
        var content: MenuPanelLayout
        var hover: Int?
        var pressed: Int?

        init(owner: CatMenu, level: Int, content: MenuPanelLayout) {
            self.owner = owner
            self.level = level
            self.content = content
            super.init(frame: .zero)
            addTrackingArea(NSTrackingArea(rect: .zero, options: [.mouseMoved, .mouseEnteredAndExited, .activeAlways, .inVisibleRect], owner: self, userInfo: nil))
        }
        required init?(coder: NSCoder) { nil }

        override var isFlipped: Bool { true }
        override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }

        override func draw(_ dirtyRect: NSRect) {
            guard let ctx = NSGraphicsContext.current?.cgContext, let owner else { return }
            let margin = MenuPanelLayout.margin
            ctx.clear(bounds)
            ctx.saveGState()
            ctx.scaleBy(x: owner.scale, y: owner.scale)
            ctx.translateBy(x: margin, y: margin)
            content.draw(in: ctx, hover: hover, pressed: pressed, openSub: level == 0 ? owner.openSub : nil)
            ctx.restoreGState()
        }

        private func index(_ event: NSEvent) -> Int? {
            let p = convert(event.locationInWindow, from: nil), scale = owner?.scale ?? 1
            return content.hit(CGPoint(x: p.x / scale - MenuPanelLayout.margin, y: p.y / scale - MenuPanelLayout.margin))
        }

        override func mouseMoved(with event: NSEvent) { setHover(index(event)) }
        override func mouseEntered(with event: NSEvent) { setHover(index(event)) }
        override func mouseExited(with event: NSEvent) { setHover(nil) }

        func setHover(_ index: Int?) {
            guard index != hover else { return }
            hover = index
            pressed = nil
            needsDisplay = true
            owner?.hoverChanged(level: level, index: index)
        }

        override func mouseDown(with event: NSEvent) { press(event) }
        override func rightMouseDown(with event: NSEvent) { press(event) }
        override func mouseUp(with event: NSEvent) { release(event) }
        override func rightMouseUp(with event: NSEvent) { release(event) }

        private func press(_ event: NSEvent) {
            pressed = index(event)
            needsDisplay = true
        }

        private func release(_ event: NSEvent) {
            let target = index(event)
            let start = pressed
            pressed = nil
            needsDisplay = true
            if let target, target == start { owner?.activate(level: level, index: target) }
        }
    }

    private let build: () -> NSMenu
    private let theme: () -> UiTheme
    private var menu: NSMenu
    private var mainPanel = Panel(takesKeys: true)
    private var subPanel = Panel(takesKeys: false)
    private var mainView: PanelView!
    private var subView: PanelView!
    private var topLeft = [CGPoint.zero, CGPoint.zero] // panel corners without the margin, screen coordinates (y up)
    fileprivate var openSub: Int?
    fileprivate var scale: CGFloat = 1
    private var work = CGRect.zero
    private var monitors: [Any] = []
    private var keyObserver: NSObjectProtocol?
    private var hoverToken = 0

    /// `anchor` is in screen coordinates. `build` and `theme` are asked again after every line that leaves the menu open.
    static func show(at anchor: CGPoint, theme: @escaping () -> UiTheme, build: @escaping () -> NSMenu) {
        current?.close()
        current = CatMenu(anchor: anchor, theme: theme, build: build)
    }

    private init(anchor: CGPoint, theme: @escaping () -> UiTheme, build: @escaping () -> NSMenu) {
        self.build = build
        self.theme = theme
        menu = build()
        let look = theme()
        let layout = MenuPanelLayout(menu: menu, main: true, theme: look)
        mainView = PanelView(owner: self, level: 0, content: layout)
        subView = PanelView(owner: self, level: 1, content: MenuPanelLayout(menu: NSMenu(), main: false, theme: look))
        mainPanel.contentView = mainView
        subPanel.contentView = subView

        let screen = NSScreen.screens.first { $0.frame.contains(anchor) } ?? NSScreen.main
        work = screen?.visibleFrame ?? CGRect(x: 0, y: 0, width: 1440, height: 900)
        // Never taller than the screen.
        let tallest = menu.items.compactMap(\.submenu).map { MenuPanelLayout(menu: $0, main: false, theme: look).size.height }
            .reduce(layout.size.height, max)
        scale = max(0.5, min(1, work.height / (tallest + 24)))

        let w = layout.size.width * scale, h = layout.size.height * scale, snow: CGFloat = look.christmas ? 8 * scale : 0
        var x = anchor.x, y = anchor.y
        if x + w > work.maxX { x = anchor.x - w }
        if y - h < work.minY { y = anchor.y + h }
        topLeft[0] = CGPoint(x: max(work.minX, min(x, work.maxX - w)), y: min(work.maxY - snow, max(y, work.minY + h)))
        place(0)
        mainPanel.makeKeyAndOrderFront(nil)

        let clicks: NSEvent.EventTypeMask = [.leftMouseDown, .rightMouseDown, .otherMouseDown]
        if let m = NSEvent.addGlobalMonitorForEvents(matching: clicks, handler: { [weak self] _ in self?.close() }) { monitors.append(m) }
        if let m = NSEvent.addLocalMonitorForEvents(matching: clicks.union(.keyDown), handler: { [weak self] event in
            guard let self else { return event }
            if event.type == .keyDown { return self.key(event) ? nil : event }
            if event.window !== self.mainPanel && event.window !== self.subPanel { self.close() }
            return event
        }) { monitors.append(m) }
        keyObserver = NotificationCenter.default.addObserver(forName: NSWindow.didResignKeyNotification, object: mainPanel, queue: .main) { [weak self] _ in
            self?.close()
        }
    }

    func close() {
        guard Self.current === self else { return }
        Self.current = nil
        Self.lastClosed = ProcessInfo.processInfo.systemUptime
        monitors.forEach(NSEvent.removeMonitor)
        monitors = []
        if let keyObserver { NotificationCenter.default.removeObserver(keyObserver) }
        keyObserver = nil
        subPanel.orderOut(nil)
        mainPanel.orderOut(nil)
    }

    private func place(_ level: Int) {
        let view: PanelView = level == 0 ? mainView : subView, panel = level == 0 ? mainPanel : subPanel
        let margin = MenuPanelLayout.margin * scale, corner = topLeft[level]
        let size = CGSize(width: view.content.size.width * scale + margin * 2, height: view.content.size.height * scale + margin * 2)
        panel.setFrame(CGRect(x: corner.x - margin, y: corner.y + margin - size.height, width: size.width, height: size.height), display: true)
        view.needsDisplay = true
    }

    private func openSubmenu(_ index: Int) {
        guard index != openSub, let submenu = mainView.content.entries[index].item.submenu else { return }
        openSub = index
        subView.hover = nil
        subView.content = MenuPanelLayout(menu: submenu, main: false, theme: theme())
        let w = subView.content.size.width * scale, h = subView.content.size.height * scale, gap = 8 * scale
        var x = topLeft[0].x + mainView.content.size.width * scale + gap
        if x + w > work.maxX { x = topLeft[0].x - gap - w }
        let y = topLeft[0].y - (mainView.content.entries[index].box.minY - 12) * scale
        topLeft[1] = CGPoint(x: max(work.minX, x), y: min(work.maxY, max(y, work.minY + h)))
        place(1)
        subPanel.orderFrontRegardless()
        mainView.needsDisplay = true
    }

    private func closeSubmenu() {
        guard openSub != nil else { return }
        openSub = nil
        subView.hover = nil
        subPanel.orderOut(nil)
        mainView.needsDisplay = true
    }

    fileprivate func hoverChanged(level: Int, index: Int?) {
        hoverToken += 1 // travelling into the submenu, or anywhere else, cancels a pending switch
        guard level == 0, let index, index != openSub else { return }
        let token = hoverToken
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.16) { [weak self] in
            guard let self, self.hoverToken == token, Self.current === self, index < self.mainView.content.entries.count else { return }
            if self.mainView.content.entries[index].item.submenu != nil { self.openSubmenu(index) } else { self.closeSubmenu() }
        }
    }

    fileprivate func activate(level: Int, index: Int) {
        let view: PanelView = level == 0 ? mainView : subView
        guard index < view.content.entries.count else { return }
        let entry = view.content.entries[index]
        if entry.item.submenu != nil {
            openSubmenu(index)
            return
        }
        guard entry.staysOpen else {
            close()
            send(entry.item)
            return
        }
        send(entry.item)
        guard Self.current === self else { return }
        rebuild()
    }

    private func send(_ item: NSMenuItem) {
        if let action = item.action { NSApp.sendAction(action, to: item.target, from: item) }
    }

    private func rebuild() {
        let openTitle = openSub.map { mainView.content.entries[$0].item.title }
        menu = build()
        let look = theme()
        mainView.content = MenuPanelLayout(menu: menu, main: true, theme: look)
        topLeft[0].y = max(topLeft[0].y, work.minY + mainView.content.size.height * scale)
        if let hover = mainView.hover, hover >= mainView.content.entries.count { mainView.hover = nil }
        place(0)
        guard let openTitle else { return }
        guard let index = mainView.content.entries.firstIndex(where: { $0.item.submenu != nil && $0.item.title == openTitle }),
              let submenu = mainView.content.entries[index].item.submenu else { return closeSubmenu() }
        openSub = index
        subView.content = MenuPanelLayout(menu: submenu, main: false, theme: look)
        if let hover = subView.hover, hover >= subView.content.entries.count { subView.hover = nil }
        place(1)
    }

    /// Arrow keys, Return, Space and Escape. Returns whether the key was used.
    private func key(_ event: NSEvent) -> Bool {
        let level = openSub != nil && subView.hover != nil ? 1 : 0
        let view: PanelView = level == 0 ? mainView : subView, entries = view.content.entries, old = view.hover

        func step(_ from: Int, _ direction: Int, sameLine: Bool) -> Int {
            let count = entries.count
            for n in 1...max(1, count) where count > 0 {
                let i = ((from + direction * n) % count + count) % count
                guard entries[i].clickable else { continue }
                let same = from >= 0 && entries[i].box.minY == entries[from].box.minY
                if sameLine { return same ? i : from }
                if !same { return i }
            }
            return from
        }
        func move(to index: Int) {
            guard index >= 0, index != old else { return }
            view.hover = index
            view.needsDisplay = true
        }

        switch event.keyCode {
        case 125: move(to: step(old ?? -1, 1, sameLine: false))
        case 126: move(to: step(old ?? 0, -1, sameLine: false))
        case 124:
            guard let old else { return true }
            let next = step(old, 1, sameLine: true)
            if next != old { move(to: next) } else if entries[old].item.submenu != nil { enterSubmenu(old) }
        case 123:
            if let old, step(old, -1, sameLine: true) != old { move(to: step(old, -1, sameLine: true)) }
            else if level == 1 { closeSubmenu() }
        case 36, 49, 76:
            guard let old else { return true }
            if entries[old].item.submenu != nil { enterSubmenu(old) } else { activate(level: level, index: old) }
        case 53:
            if openSub != nil { closeSubmenu() } else { close() }
        default: return false
        }
        return true
    }

    private func enterSubmenu(_ index: Int) {
        openSubmenu(index)
        subView.hover = subView.content.entries.firstIndex { $0.clickable }
        subView.needsDisplay = true
    }
}
