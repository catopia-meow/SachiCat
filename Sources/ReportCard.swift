import AppKit
import CoreText

/// The shareable cards (today, this week, achievements) and the notice above the cat. Layout and
/// wording match windows/src/ReportCard.hpp; change both together.
enum ReportCard {
    enum Page { case day, week, achievements }
    private enum Align { case left, center, right }

    private static let backdrop = 0xC9CEC4 // behind the cat, so black and white cats both stand out

    static let size = CGSize(width: 400, height: 500)
    private static let chartArea = CGRect(x: 24, y: 330, width: 352, height: 88)

    private static func rgb(_ hex: Int, _ alpha: CGFloat = 1) -> CGColor { ProgressArt.rgb(hex, alpha) }

    private static func makeLine(_ value: String, _ size: CGFloat, _ color: NSColor, bold: Bool, alpha: CGFloat) -> (line: CTLine, width: CGFloat) {
        let attributes: [NSAttributedString.Key: Any] = [
            .font: NSFont.systemFont(ofSize: size, weight: bold ? .bold : .regular),
            NSAttributedString.Key(kCTForegroundColorAttributeName as String): color.withAlphaComponent(alpha).cgColor
        ]
        let line = CTLineCreateWithAttributedString(NSAttributedString(string: value, attributes: attributes))
        return (line, CGFloat(CTLineGetTypographicBounds(line, nil, nil, nil)))
    }

    /// `y` is the top of the line, as in GDI+. Baselines are placed by size, so Chinese and Latin
    /// text on the same row line up whichever font each uses.
    private static func text(_ ctx: CGContext, _ value: String, _ x: CGFloat, _ y: CGFloat, _ size: CGFloat, _ color: NSColor,
                             bold: Bool = false, align: Align = .left, alpha: CGFloat = 1) {
        let (line, width) = makeLine(value, size, color, bold: bold, alpha: alpha)
        let left = align == .left ? x : (align == .center ? x - width / 2 : x - width)
        ctx.saveGState()
        ctx.textMatrix = CGAffineTransform(scaleX: 1, y: -1)
        ctx.textPosition = CGPoint(x: left, y: y + size * 1.08)
        CTLineDraw(line, ctx)
        ctx.restoreGState()
    }

    static func button(_ ctx: CGContext, _ title: String, in rect: CGRect, fill: NSColor, ink: NSColor, bold: Bool) {
        rounded(ctx, rect, 10, fill.cgColor)
        text(ctx, title, rect.midX, rect.midY - 9.5, 13, ink, bold: bold, align: .center)
    }

    static func rounded(_ ctx: CGContext, _ rect: CGRect, _ radius: CGFloat, _ color: CGColor) {
        let corner = min(radius, rect.width / 2, rect.height / 2)
        guard corner > 0 else { return }
        ctx.setFillColor(color)
        ctx.addPath(CGPath(roundedRect: rect, cornerWidth: corner, cornerHeight: corner, transform: nil))
        ctx.fillPath()
    }

    private static func dateText(_ serial: Int, weekday: Bool) -> String {
        let date = DayNumber.date(serial)
        let name = ["周一", "周二", "周三", "周四", "周五", "周六", "周日"][DayNumber.weekday(serial)]
        return "\(date.month)月\(date.day)日" + (weekday ? " \(name)" : "")
    }

    /// The cat at its desk, in the skin and clothes it wears now.
    private static func portrait(_ ctx: CGContext, _ cat: CatPhysics, in rect: CGRect) {
        rounded(ctx, rect, 14, rgb(backdrop))
        ctx.saveGState()
        let scale: CGFloat = 0.60
        ctx.translateBy(x: rect.midX - 192 * scale, y: rect.maxY - 306 * scale)
        ctx.scaleBy(x: scale, y: scale)
        let pose = CatPhysics()
        pose.accessory = cat.accessory
        pose.outfit = cat.outfit
        CatRenderer.draw(in: ctx, physics: pose, showPermissionPill: false)
        ctx.restoreGState()
    }

    private struct Summary {
        var keys = 0, pets = 0, treats = 0, peakKpm = 0, activeDays = 0
        var average: Int { activeDays > 0 ? keys / activeDays : 0 }

        init(_ tracker: ProgressTracker, first: Int, days: Int) {
            for offset in 0..<days {
                let day = tracker.day(first + offset)
                keys += day.keys
                pets += day.pets
                treats += day.treats
                peakKpm = max(peakKpm, day.peakKpm)
                activeDays += day.active ? 1 : 0
            }
        }
    }

    private static func barCount(_ page: Page) -> Int {
        switch page {
        case .day: return 24
        case .week: return 7
        case .achievements: return 0
        }
    }

    /// The bar whose column is under a point on the card.
    static func bar(at point: CGPoint, page: Page) -> Int? {
        let count = barCount(page)
        guard count > 0, chartArea.insetBy(dx: 0, dy: -13).contains(point) else { return nil }
        return min(count - 1, Int((point.x - chartArea.minX) / (chartArea.width / CGFloat(count))))
    }

    private static func chart(_ ctx: CGContext, _ theme: UiTheme, _ tracker: ProgressTracker, _ page: Page, first: Int, hovered: Int?) {
        let count = barCount(page)
        let values = page == .day ? tracker.day(first).hours : (0..<count).map { tracker.day(first + $0).keys }
        let most = values.max() ?? 0
        let best = values.firstIndex(of: most) ?? 0
        text(ctx, page == .day ? "每小时击键" : "每天击键", chartArea.minX, chartArea.minY - 34, 12, theme.text, bold: true)
        if most > 0 {
            let shown = hovered ?? best
            let name = page == .day ? "\(shown) 点" : dateText(first + shown, weekday: true)
            text(ctx, "\(shown == best ? "最忙 " : "")\(name) · \(grouped(values[shown])) 次",
                 chartArea.maxX, chartArea.minY - 34, 12, theme.subtext, align: .right)
        } else {
            text(ctx, "还没有分时记录", chartArea.midX, chartArea.minY + 34, 12, theme.subtext, align: .center)
        }

        let slot = chartArea.width / CGFloat(count)
        let width = min(slot - 3, 26)
        for (i, value) in values.enumerated() where value > 0 {
            let height = max(3, chartArea.height * CGFloat(value) / CGFloat(most))
            let rect = CGRect(x: chartArea.minX + slot * CGFloat(i) + (slot - width) / 2, y: chartArea.maxY - height,
                              width: width, height: height)
            ctx.saveGState()
            ctx.clip(to: rect) // round only the top corners
            rounded(ctx, CGRect(x: rect.minX, y: rect.minY, width: width, height: height + 8), min(4, width / 2), theme.accent.cgColor)
            ctx.restoreGState()
            if i == hovered {
                rounded(ctx, CGRect(x: rect.minX, y: chartArea.maxY + 2, width: width, height: 2), 1, theme.text.cgColor)
            }
        }
        ctx.setFillColor(theme.line.cgColor)
        ctx.fill(CGRect(x: chartArea.minX, y: chartArea.maxY, width: chartArea.width, height: 1))
        for i in 0..<count where page == .week || i % 6 == 0 {
            let label = page == .day ? "\(i)" : ["一", "二", "三", "四", "五", "六", "日"][i]
            text(ctx, label, chartArea.minX + slot * (CGFloat(i) + 0.5), chartArea.maxY + 6, 10.5, theme.subtext, align: .center)
        }
    }

    private static func stat(_ ctx: CGContext, _ theme: UiTheme, _ x: CGFloat, _ label: String, _ value: String) {
        rounded(ctx, CGRect(x: x, y: 222, width: 112, height: 56), 11, theme.raised.cgColor)
        text(ctx, label, x + 12, 230, 11, theme.subtext)
        text(ctx, value, x + 12, 246, 18, theme.text, bold: true)
    }

    private static func footer(_ ctx: CGContext, _ theme: UiTheme) {
        text(ctx, "SachiCat 桌宠", 24, 474, 10.5, theme.subtext, bold: true)
        text(ctx, "只统计次数，不记录按键内容", 376, 474, 10.5, theme.subtext, align: .right)
    }

    private static func report(_ ctx: CGContext, _ theme: UiTheme, _ tracker: ProgressTracker, _ cat: CatPhysics, _ page: Page, back: Int, hovered: Int?) {
        let daily = page == .day
        let days = daily ? 1 : 7
        let first = daily ? tracker.today.serial - back : DayNumber.weekStart(tracker.today.serial) - 7 * back
        let now = Summary(tracker, first: first, days: days)
        text(ctx, daily ? "打字日报" : "打字周报", 24, 20, 20, theme.text, bold: true)
        text(ctx, daily ? dateText(first, weekday: true) : "\(dateText(first, weekday: false)) – \(dateText(first + 6, weekday: false))",
             376, 26, 12, theme.subtext, align: .right)

        text(ctx, daily ? (back == 0 ? "今天敲了" : "这天敲了") : (back == 0 ? "这周敲了" : "上周敲了"), 24, 78, 13, theme.subtext)
        let number = grouped(now.keys)
        text(ctx, number, 24, 96, number.count > 7 ? 32 : 40, theme.text, bold: true)
        text(ctx, "次键盘", 24, 151, 13, theme.subtext)
        // Compare with the period before it only when that period was recorded and is complete.
        let previous = first - days
        let before = Summary(tracker, first: previous, days: days)
        if back > 0 && previous >= tracker.oldestDay && before.keys > 0 {
            let change = now.keys - before.keys
            let than = daily ? "比前一天" : "比前一周"
            text(ctx, change == 0 ? "\(than)一样多" : "\(than)\(change > 0 ? "多" : "少") \(grouped(abs(change)))", 24, 177, 12, theme.subtext)
        } else if before.keys > 0 {
            text(ctx, "\(daily ? "昨天" : "上周") \(grouped(before.keys))", 24, 177, 12, theme.subtext)
        }
        portrait(ctx, cat, in: CGRect(x: 196, y: 58, width: 180, height: 148))

        if daily { stat(ctx, theme, 24, "最高手速", "\(grouped(now.peakKpm)) KPM") }
        else { stat(ctx, theme, 24, "平均每天", grouped(now.average)) }
        stat(ctx, theme, 144, "摸猫", "\(grouped(now.pets)) 次")
        stat(ctx, theme, 264, "喂零食", "\(grouped(now.treats)) 次")

        chart(ctx, theme, tracker, page, first: first, hovered: hovered)
        text(ctx, catRemark(keys: daily ? now.keys : now.average), 24, 446, 12.5, theme.text)
        footer(ctx, theme)
    }

    private static func achievements(_ ctx: CGContext, _ theme: UiTheme, _ tracker: ProgressTracker) {
        text(ctx, "好感与成就", 24, 20, 20, theme.text, bold: true)
        text(ctx, "已解锁 \(tracker.unlockedCount) / \(Achievement.all.count)", 376, 26, 12, theme.subtext, align: .right)
        let level = tracker.level
        text(ctx, tracker.levelTitle, 24, 60, 24, theme.text, bold: true)
        let next = level == ProgressTracker.levels.count ? "好感 \(grouped(tracker.affection))"
            : "还差 \(grouped(ProgressTracker.levels[level].points - tracker.affection)) 点到 Lv.\(level + 1)"
        text(ctx, next, 376, 71, 12, theme.subtext, align: .right)
        rounded(ctx, CGRect(x: 24, y: 100, width: 352, height: 8), 4, theme.line.cgColor)
        rounded(ctx, CGRect(x: 24, y: 100, width: max(8, 352 * CGFloat(tracker.levelFraction)), height: 8), 4, theme.accent.cgColor)
        text(ctx, "打字、摸猫、喂零食都会涨好感，每天有上限。连续陪伴 \(tracker.currentStreak) 天。", 24, 118, 11.5, theme.subtext)

        for (i, item) in Achievement.all.enumerated() {
            let done = tracker.isUnlocked(i)
            let x: CGFloat = i % 2 == 1 ? 204 : 24, y = 146 + CGFloat(i / 2) * 53
            rounded(ctx, CGRect(x: x, y: y, width: 172, height: 47), 11, theme.raised.cgColor)
            ctx.saveGState()
            ctx.translateBy(x: x + 24, y: y + 23.5)
            let badge = CGRect(x: -15, y: -15, width: 30, height: 30)
            if item.reward == .none {
                ctx.setFillColor((done ? theme.accent : theme.line).cgColor)
                ctx.fillEllipse(in: badge)
                ProgressArt.paw(ctx, done ? theme.panel : theme.subtext)
            } else {
                ctx.setFillColor((done ? theme.text : theme.line).cgColor)
                ctx.fillEllipse(in: badge)
                ProgressArt.icon(ctx, item.reward)
                if !done {
                    ctx.setFillColor(theme.line.withAlphaComponent(0.62).cgColor)
                    ctx.fillEllipse(in: badge.insetBy(dx: -1, dy: -1))
                }
            }
            ctx.restoreGState()
            text(ctx, item.title, x + 46, y + 7, 13, done ? theme.text : theme.subtext, bold: true)
            text(ctx, done && item.reward != .none ? "已获得\(item.reward.title)" : item.rule, x + 46, y + 27, 10.5, theme.subtext)
            if !done {
                let percent = min(99, tracker.progress(toward: item) * 100 / item.target)
                text(ctx, "\(percent)%", x + 164, y + 9, 10.5, theme.subtext, align: .right)
            }
        }
        footer(ctx, theme)
    }

    /// Draws one card in a flipped 400x500 space.
    static func draw(_ ctx: CGContext, _ tracker: ProgressTracker, cat: CatPhysics, page: Page, back: Int, hovered: Int? = nil) {
        let theme = UiTheme.forOutfit(cat.outfit)
        if page == .achievements { achievements(ctx, theme, tracker) }
        else { report(ctx, theme, tracker, cat, page, back: back, hovered: hovered) }
    }

    // MARK: - Notice above the cat

    static let noticeSeconds: CGFloat = 5.5

    static func notice(_ ctx: CGContext, _ item: ProgressTracker.Notice, age: CGFloat, theme: UiTheme) {
        let alpha = CatPhysics.ease(age / 0.25) * CatPhysics.ease((noticeSeconds - age) / 0.45)
        guard alpha > 0.01 else { return }
        let inner = max(makeLine(item.title, 13, theme.text, bold: true, alpha: 1).width,
                        makeLine(item.detail, 11, theme.subtext, bold: false, alpha: 1).width)
        let width = min(inner + 56, 352)
        let x = CatPhysics.seatAnchor.x - width / 2, y = 6 - 6 * (1 - CatPhysics.ease(age / 0.25))
        rounded(ctx, CGRect(x: x, y: y, width: width, height: 44), 11, theme.panel.withAlphaComponent(0.94 * alpha).cgColor)
        if alpha > 0.6 {
            ctx.saveGState()
            ctx.translateBy(x: x + 23, y: y + 22)
            ProgressArt.paw(ctx, theme.accent)
            ctx.restoreGState()
        }
        text(ctx, item.title, x + 42, y + 6, 13, theme.text, bold: true, alpha: alpha)
        text(ctx, item.detail, x + 42, y + 24, 11, theme.subtext, alpha: alpha)
    }
}
