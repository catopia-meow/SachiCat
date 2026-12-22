import AppKit

/// Colours and shared shapes of the icon bar, tooltips, key bubbles and right-click menu.
/// Keep in step with windows/src/UiTheme.hpp. All drawing expects a flipped (y down) context.
struct UiTheme {
    let christmas: Bool
    let panel: NSColor      // menu and icon bar background
    let panelEdge: NSColor  // thin lower edge of the icon bar
    let raised: NSColor     // track behind segmented buttons
    let line: NSColor       // separators
    let hover: NSColor      // hovered menu row
    let text: NSColor, subtext: NSColor
    let accent: NSColor     // "on" eyes, today's count, selection rings
    let lit: NSColor        // "on" bar drawn on a keycap
    let cap: NSColor, capEdge: NSColor, capInk: NSColor
    let tip: NSColor, tipText: NSColor

    static let everyday = UiTheme(
        christmas: false, panel: hex(0x18181B), panelEdge: hex(0x0C0C0E), raised: hex(0x242428), line: hex(0x313136),
        hover: hex(0x2A2A2F), text: hex(0xF4F2EA), subtext: hex(0xA6A59E), accent: hex(0xC8F440), lit: hex(0x6E8F00),
        cap: hex(0xF7F6F0), capEdge: hex(0xBDBAB0), capInk: hex(0x1F1F24), tip: hex(0x18181B), tipText: hex(0xF4F2EA))

    static let christmasEve = UiTheme(
        christmas: true, panel: hex(0x14352B), panelEdge: hex(0x0C241D), raised: hex(0x1D4538), line: hex(0x2A5546),
        hover: hex(0x1F4A3C), text: hex(0xFBF4E6), subtext: hex(0xA9C2B5), accent: hex(0xF2C14E), lit: hex(0xC2392F),
        cap: hex(0xFBF4E6), capEdge: hex(0xC9BCA2), capInk: hex(0x14352B), tip: hex(0xB8322A), tipText: hex(0xFFF6E8))

    /// The interface dresses up together with the cat, so the holiday switch covers both.
    static func forOutfit(_ outfit: Season.Outfit) -> UiTheme {
        outfit == .santaHat ? christmasEve : everyday
    }

    static func hex(_ value: Int, _ alpha: CGFloat = 1) -> NSColor {
        NSColor(srgbRed: CGFloat((value >> 16) & 255) / 255, green: CGFloat((value >> 8) & 255) / 255,
                blue: CGFloat(value & 255) / 255, alpha: alpha)
    }

    static func mix(_ a: NSColor, _ b: NSColor, _ t: CGFloat) -> NSColor {
        a.usingColorSpace(.sRGB)?.blended(withFraction: t, of: b.usingColorSpace(.sRGB) ?? b) ?? a
    }

    static func fillRound(_ ctx: CGContext, _ color: NSColor, _ rect: CGRect, _ radius: CGFloat) {
        guard rect.width > 0 && rect.height > 0 else { return }
        let r = min(radius, rect.width / 2, rect.height / 2)
        ctx.setFillColor(color.cgColor)
        ctx.addPath(CGPath(roundedRect: rect, cornerWidth: r, cornerHeight: r, transform: nil))
        ctx.fillPath()
    }

    /// Snow lying along a top edge: smooth above, uneven drips below. `size` 1 suits the menu.
    static func drawSnow(_ ctx: CGContext, x: CGFloat, y: CGFloat, width: CGFloat, size: CGFloat) {
        let widths: [CGFloat] = [22, 17, 26, 19, 24, 16, 28], drips: [CGFloat] = [8, 6, 11, 5, 9, 6, 10]
        let r = min(9 * size, width / 2), base = y + 10 * size, right = x + width
        let p = CGMutablePath()
        p.move(to: CGPoint(x: x, y: base))
        p.addLine(to: CGPoint(x: x, y: y + r))
        p.addQuadCurve(to: CGPoint(x: x + r, y: y), control: CGPoint(x: x, y: y))
        p.addLine(to: CGPoint(x: right - r, y: y))
        p.addQuadCurve(to: CGPoint(x: right, y: y + r), control: CGPoint(x: right, y: y))
        p.addLine(to: CGPoint(x: right, y: base))
        var at = right, i = 0
        while at > x + 0.1 {
            var step = widths[i % 7] * size
            if at - step < x + 10 * size { step = at - x }
            let next = at - step, drip = drips[i % 7] * size * 0.667
            p.addCurve(to: CGPoint(x: next, y: base), control1: CGPoint(x: at - step / 3, y: base + drip),
                       control2: CGPoint(x: next + step / 3, y: base + drip))
            at = next
            i += 1
        }
        p.closeSubpath()
        ctx.setFillColor(NSColor.white.cgColor)
        ctx.addPath(p)
        ctx.fillPath()
    }

    /// A string of coloured lights hanging in `loops` swags below y.
    static func drawLights(_ ctx: CGContext, x: CGFloat, y: CGFloat, width: CGFloat, loops: Int) {
        let bulbs = [0xE4574B, 0xF2C14E, 0x8CCB9B, 0xFBF4E6]
        let loop = width / CGFloat(loops), sag: CGFloat = 8, wire = hex(0x6F9A86).cgColor
        var n = 0
        for i in 0..<loops {
            let left = x + loop * CGFloat(i)
            ctx.setStrokeColor(wire)
            ctx.setLineWidth(1.2)
            ctx.move(to: CGPoint(x: left, y: y))
            ctx.addCurve(to: CGPoint(x: left + loop, y: y), control1: CGPoint(x: left + loop / 3, y: y + sag * 4 / 3),
                         control2: CGPoint(x: left + loop * 2 / 3, y: y + sag * 4 / 3))
            ctx.strokePath()
            for t in [0.25, 0.5, 0.75] as [CGFloat] {
                let bx = left + loop * t, by = y + sag * 4 * t * (1 - t)
                ctx.setFillColor(wire)
                ctx.fill(CGRect(x: bx - 1.3, y: by - 0.5, width: 2.6, height: 3))
                ctx.setFillColor(hex(bulbs[n % 4]).cgColor)
                ctx.fillEllipse(in: CGRect(x: bx - 2.8, y: by + 2, width: 5.6, height: 7.6))
                n += 1
            }
        }
    }

    /// The menu's check mark: an open cat eye when on, a closed one when off.
    func drawEye(_ ctx: CGContext, at c: CGPoint, open: Bool) {
        if open {
            ctx.setFillColor(accent.cgColor)
            ctx.fillEllipse(in: CGRect(x: c.x - 10, y: c.y - 7.8, width: 20, height: 15.6))
            ctx.setFillColor(panel.cgColor)
            ctx.fillEllipse(in: CGRect(x: c.x - 2.5, y: c.y - 6, width: 5, height: 12))
        } else {
            ctx.saveGState()
            ctx.setStrokeColor(subtext.cgColor)
            ctx.setLineWidth(2)
            ctx.setLineCap(.round)
            ctx.move(to: CGPoint(x: c.x - 8.5, y: c.y - 1.5))
            ctx.addCurve(to: CGPoint(x: c.x + 8.5, y: c.y - 1.5), control1: CGPoint(x: c.x - 3, y: c.y + 3.2),
                         control2: CGPoint(x: c.x + 3, y: c.y + 3.2))
            ctx.strokePath()
            ctx.restoreGState()
        }
    }

    /// Key bubbles: milk white normally, red, green and cream caps at Christmas.
    func bubble(for label: String) -> (face: NSColor, edge: NSColor, ink: NSColor) {
        guard christmas else { return (cap, Self.hex(0x26262B), capInk) }
        switch (label.utf16.first ?? 0) % 3 {
        case 0: return (Self.hex(0x2C7A5B), Self.hex(0x174A36), .white)
        case 1: return (cap, capEdge, capInk)
        default: return (Self.hex(0xC2392F), Self.hex(0x7F211B), Self.hex(0xFFF6E8))
        }
    }

    /// Draws one line of text, vertically centred in `rect`. The current NSGraphicsContext must be flipped.
    static func drawText(_ string: String, size: CGFloat, weight: NSFont.Weight = .regular, color: NSColor,
                         in rect: CGRect, align: NSTextAlignment = .left, wrap: Bool = false) {
        let style = NSMutableParagraphStyle()
        style.alignment = align
        style.lineBreakMode = wrap ? .byWordWrapping : .byTruncatingTail
        let text = NSAttributedString(string: string, attributes: [
            .font: NSFont.systemFont(ofSize: size, weight: weight), .foregroundColor: color, .paragraphStyle: style])
        let options: NSString.DrawingOptions = [.usesLineFragmentOrigin, .truncatesLastVisibleLine]
        let height = min(rect.height, ceil(text.boundingRect(with: rect.size, options: options).height))
        text.draw(with: CGRect(x: rect.minX, y: rect.midY - height / 2, width: rect.width, height: height), options: options)
    }

    static func textWidth(_ string: String, size: CGFloat, weight: NSFont.Weight = .regular) -> CGFloat {
        ceil((string as NSString).size(withAttributes: [.font: NSFont.systemFont(ofSize: size, weight: weight)]).width)
    }
}
