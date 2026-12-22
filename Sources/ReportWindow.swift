import AppKit
import UniformTypeIdentifiers

/// The window that shows the cards and saves or copies them as pictures.
/// Matches windows/src/ReportWindow.hpp.
final class ReportWindow: NSObject, NSWindowDelegate {
    private var window: NSWindow?
    private var refresh: Timer?

    func show(_ tracker: ProgressTracker, cat: CatPhysics, page: ReportCard.Page) {
        if let view = window?.contentView as? ReportView {
            view.turn(to: page)
        } else {
            let view = ReportView(tracker, cat: cat, page: page)
            let window = NSWindow(contentRect: view.frame, styleMask: [.titled, .closable, .miniaturizable], backing: .buffered, defer: false)
            window.title = "SachiCat 猫猫档案"
            window.appearance = NSAppearance(named: .darkAqua)
            window.isReleasedWhenClosed = false
            window.delegate = self
            window.contentView = view
            window.center()
            self.window = window
            let timer = Timer(timeInterval: 1, repeats: true) { [weak view] _ in view?.needsDisplay = true }
            timer.tolerance = 0.2
            RunLoop.main.add(timer, forMode: .common)
            refresh = timer
        }
        NSApp.activate(ignoringOtherApps: true)
        window?.makeKeyAndOrderFront(nil)
        window?.makeFirstResponder(window?.contentView)
    }

    func windowWillClose(_ notification: Notification) {
        refresh?.invalidate()
        refresh = nil
        window = nil
    }
}

final class ReportView: NSView {
    private enum Button: CaseIterable { case day, week, achievements, older, newer, copy, save }

    static let size = CGSize(width: 440, height: 618)
    private static let cardOrigin = CGPoint(x: 20, y: 60)
    private static let exportScale: CGFloat = 2.5

    private let tracker: ProgressTracker
    private let cat: CatPhysics
    private var page: ReportCard.Page
    private var back = 0 // days or weeks before the current one
    private var hoveredButton: Button?
    private var hoveredBar: Int?
    private var copied = false

    init(_ tracker: ProgressTracker, cat: CatPhysics, page: ReportCard.Page) {
        self.tracker = tracker
        self.cat = cat
        self.page = page
        super.init(frame: CGRect(origin: .zero, size: Self.size))
        addTrackingArea(NSTrackingArea(rect: .zero, options: [.mouseMoved, .mouseEnteredAndExited, .activeInKeyWindow, .inVisibleRect],
                                       owner: self, userInfo: nil))
    }

    required init?(coder: NSCoder) { nil }

    override var isFlipped: Bool { true }
    override var acceptsFirstResponder: Bool { true }

    func turn(to page: ReportCard.Page) {
        self.page = page
        back = 0
        copied = false
        hoveredBar = nil
        needsDisplay = true
    }

    private func frame(of button: Button) -> CGRect {
        switch button {
        case .day: return CGRect(x: 20, y: 14, width: 126, height: 34)
        case .week: return CGRect(x: 157, y: 14, width: 126, height: 34)
        case .achievements: return CGRect(x: 294, y: 14, width: 126, height: 34)
        case .older: return CGRect(x: 20, y: 572, width: 76, height: 34)
        case .newer: return CGRect(x: 104, y: 572, width: 76, height: 34)
        case .copy: return CGRect(x: 224, y: 572, width: 94, height: 34)
        case .save: return CGRect(x: 326, y: 572, width: 94, height: 34)
        }
    }

    private func title(of button: Button) -> String {
        switch button {
        case .day: return "日报"
        case .week: return "周报"
        case .achievements: return "好感与成就"
        case .older: return page == .day ? "前一天" : "上一周"
        case .newer: return page == .day ? "后一天" : "下一周"
        case .copy: return copied ? "已复制" : "复制图片"
        case .save: return "保存图片"
        }
    }

    private func isVisible(_ button: Button) -> Bool { page != .achievements || (button != .older && button != .newer) }
    private func isEnabled(_ button: Button) -> Bool {
        switch button {
        case .newer: return back > 0
        case .older: return back < (page == .day ? ProgressTracker.historyDays - 1 : 1)
        default: return true
        }
    }
    private func isSelected(_ button: Button) -> Bool {
        switch button {
        case .day: return page == .day
        case .week: return page == .week
        case .achievements: return page == .achievements
        default: return false
        }
    }

    override func draw(_ dirtyRect: NSRect) {
        guard let ctx = NSGraphicsContext.current?.cgContext else { return }
        paint(ctx)
    }

    /// Paints the whole window in a flipped context; also used by the checks.
    func paint(_ ctx: CGContext) {
        let theme = UiTheme.forOutfit(cat.outfit)
        ctx.setFillColor(theme.panelEdge.cgColor)
        ctx.fill(CGRect(origin: .zero, size: Self.size))
        for button in Button.allCases where isVisible(button) {
            let selected = isSelected(button), enabled = isEnabled(button)
            let fill = selected ? theme.accent : (hoveredButton == button && enabled ? theme.line : theme.raised)
            let ink = selected ? theme.panel : (enabled ? theme.text : UiTheme.mix(theme.panel, theme.subtext, 0.5))
            ReportCard.button(ctx, title(of: button), in: frame(of: button), fill: fill, ink: ink, bold: selected)
        }
        ReportCard.rounded(ctx, CGRect(origin: Self.cardOrigin, size: ReportCard.size), 16, theme.panel.cgColor)
        ctx.saveGState()
        ctx.translateBy(x: Self.cardOrigin.x, y: Self.cardOrigin.y)
        ReportCard.draw(ctx, tracker, cat: cat, page: page, back: back, hovered: hoveredBar)
        ctx.restoreGState()
    }

    // MARK: - Pointer and keys

    private func button(at point: CGPoint) -> Button? {
        Button.allCases.first { isVisible($0) && isEnabled($0) && frame(of: $0).contains(point) }
    }

    private func hover(_ point: CGPoint?) {
        let button = point.flatMap { self.button(at: $0) }
        let bar = point.flatMap { ReportCard.bar(at: CGPoint(x: $0.x - Self.cardOrigin.x, y: $0.y - Self.cardOrigin.y), page: page) }
        if button == hoveredButton && bar == hoveredBar { return }
        hoveredButton = button
        hoveredBar = bar
        needsDisplay = true
    }

    override func mouseMoved(with event: NSEvent) { hover(convert(event.locationInWindow, from: nil)) }
    override func mouseExited(with event: NSEvent) { hover(nil) }
    override func mouseDown(with event: NSEvent) {
        if let button = self.button(at: convert(event.locationInWindow, from: nil)) { activate(button) }
    }

    override func keyDown(with event: NSEvent) {
        switch event.keyCode {
        case 53: window?.close()
        case 123: activate(.older)
        case 124: activate(.newer)
        default: super.keyDown(with: event)
        }
    }

    override func performKeyEquivalent(with event: NSEvent) -> Bool {
        guard event.modifierFlags.intersection([.command, .shift, .option, .control]) == .command else { return super.performKeyEquivalent(with: event) }
        switch event.charactersIgnoringModifiers {
        case "c": activate(.copy)
        case "s": activate(.save)
        case "w": window?.close()
        default: return super.performKeyEquivalent(with: event)
        }
        return true
    }

    private func activate(_ button: Button) {
        guard isVisible(button), isEnabled(button) else { return }
        copied = false
        hoveredBar = nil
        switch button {
        case .day: turn(to: .day)
        case .week: turn(to: .week)
        case .achievements: turn(to: .achievements)
        case .older: back += 1
        case .newer: back -= 1
        case .copy: copied = copyPicture()
        case .save: savePicture()
        }
        needsDisplay = true
    }

    // MARK: - Pictures

    private func picture() -> Data? {
        let width = Int(ReportCard.size.width * Self.exportScale), height = Int(ReportCard.size.height * Self.exportScale)
        guard let space = CGColorSpace(name: CGColorSpace.sRGB),
              let ctx = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: 0, space: space,
                                  bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else { return nil }
        ctx.setFillColor(UiTheme.forOutfit(cat.outfit).panel.cgColor)
        ctx.fill(CGRect(x: 0, y: 0, width: width, height: height))
        ctx.translateBy(x: 0, y: CGFloat(height))
        ctx.scaleBy(x: Self.exportScale, y: -Self.exportScale)
        ReportCard.draw(ctx, tracker, cat: cat, page: page, back: back)
        return ctx.makeImage().flatMap { NSBitmapImageRep(cgImage: $0).representation(using: .png, properties: [:]) }
    }

    private func copyPicture() -> Bool {
        guard let data = picture(), let image = NSImage(data: data) else { return false }
        let board = NSPasteboard.general
        board.clearContents()
        return board.writeObjects([image])
    }

    private func savePicture() {
        guard let window, let data = picture() else { return } // the card as it looked when the button was pressed
        let panel = NSSavePanel()
        panel.allowedContentTypes = [.png]
        if page == .achievements {
            panel.nameFieldStringValue = "SachiCat 好感与成就.png"
        } else {
            let today = tracker.today.serial
            let date = DayNumber.date(page == .day ? today - back : DayNumber.weekStart(today) - 7 * back)
            panel.nameFieldStringValue = String(format: "SachiCat %@ %04d-%02d-%02d.png", page == .day ? "打字日报" : "打字周报",
                                                date.year, date.month, date.day)
        }
        panel.beginSheetModal(for: window) { response in
            guard response == .OK, let url = panel.url else { return }
            do {
                try data.write(to: url, options: .atomic)
            } catch {
                let alert = NSAlert()
                alert.alertStyle = .warning
                alert.messageText = "图片没有保存成功，请换一个文件夹再试。"
                alert.beginSheetModal(for: window)
            }
        }
    }
}
