import AppKit

/// The wearable rewards. Each shape is drawn around its own origin so the cat and the achievements
/// page share it. Coordinates match windows/src/ProgressArt.hpp; change both together.
enum ProgressArt {
    static func rgb(_ hex: Int, _ alpha: CGFloat = 1) -> CGColor {
        CGColor(srgbRed: CGFloat((hex >> 16) & 255) / 255, green: CGFloat((hex >> 8) & 255) / 255,
                blue: CGFloat(hex & 255) / 255, alpha: alpha)
    }

    private static func dot(_ ctx: CGContext, _ hex: Int, _ x: CGFloat, _ y: CGFloat, _ radius: CGFloat) {
        ctx.setFillColor(rgb(hex))
        ctx.fillEllipse(in: CGRect(x: x - radius, y: y - radius, width: radius * 2, height: radius * 2))
    }

    private static func fillAndEdge(_ ctx: CGContext, _ path: CGPath, fill: Int, edge: Int, width: CGFloat) {
        ctx.setFillColor(rgb(fill))
        ctx.addPath(path)
        ctx.fillPath()
        ctx.setStrokeColor(rgb(edge))
        ctx.setLineWidth(width)
        ctx.setLineJoin(.round)
        ctx.addPath(path)
        ctx.strokePath()
    }

    private static func crown(_ ctx: CGContext) {
        let shape = CGMutablePath()
        shape.addLines(between: [CGPoint(x: -13, y: 6), CGPoint(x: -15, y: -7), CGPoint(x: -7.5, y: -1), CGPoint(x: 0, y: -11),
                                 CGPoint(x: 7.5, y: -1), CGPoint(x: 15, y: -7), CGPoint(x: 13, y: 6)])
        shape.closeSubpath()
        ctx.setFillColor(rgb(0xF2C14E))
        ctx.addPath(shape)
        ctx.fillPath()
        ctx.setFillColor(rgb(0xD99A2B))
        ctx.fill(CGRect(x: -13.4, y: 2.2, width: 26.8, height: 3.8))
        ctx.setStrokeColor(rgb(0x8A5A14))
        ctx.setLineWidth(1.2)
        ctx.setLineJoin(.round)
        ctx.addPath(shape)
        ctx.strokePath()
        dot(ctx, 0xD8433B, 0, -11, 2.2)
        dot(ctx, 0x5AA9E6, -15, -7, 1.8)
        dot(ctx, 0x5AA9E6, 15, -7, 1.8)
    }

    private static func flower(_ ctx: CGContext, at center: CGPoint, size: CGFloat, petal: Int) {
        for i in 0..<5 {
            let angle = CGFloat(i) * 1.2566371 - 1.5707963
            dot(ctx, petal, center.x + cos(angle) * size * 0.62, center.y + sin(angle) * size * 0.62, size * 0.52)
        }
        dot(ctx, 0xF2C14E, center.x, center.y, size * 0.42)
    }

    /// `at` maps a point on the unturned head to where it appears once the head has turned.
    private static func flowerCrown(_ ctx: CGContext, at place: (CGFloat, CGFloat) -> CGPoint) {
        let spots: [(CGFloat, CGFloat, Int)] = [
            (-30, -15, 0xF6F1E4), (-20.5, -22.5, 0xF08CA0), (-10.5, -26.5, 0xF6F1E4), (0, -28, 0xF3A65A),
            (10.5, -26.5, 0xF6F1E4), (20.5, -22.5, 0xF08CA0), (30, -15, 0xF6F1E4)
        ]
        let points = spots.map { place($0.0, $0.1) }
        // The same cardinal spline GDI+ draws, as Bézier pieces.
        let vine = CGMutablePath()
        vine.move(to: points[0])
        for i in 0..<(points.count - 1) {
            let before = points[max(0, i - 1)], from = points[i], to = points[i + 1], after = points[min(points.count - 1, i + 2)]
            vine.addCurve(to: to, control1: CGPoint(x: from.x + (to.x - before.x) / 6, y: from.y + (to.y - before.y) / 6),
                          control2: CGPoint(x: to.x - (after.x - from.x) / 6, y: to.y - (after.y - from.y) / 6))
        }
        ctx.setStrokeColor(rgb(0x5E9B57))
        ctx.setLineWidth(3.2)
        ctx.setLineCap(.round)
        ctx.addPath(vine)
        ctx.strokePath()
        for (i, point) in points.enumerated() {
            flower(ctx, at: point, size: i % 2 == 1 ? 6.4 : 5.4, petal: spots[i].2)
        }
    }

    /// Used for the bow on the ear and, wider and flatter, for the bow tie.
    private static func bow(_ ctx: CGContext, cloth: Int, shade: Int, width: CGFloat, height: CGFloat) {
        for side: CGFloat in [-1, 1] {
            let loop = CGMutablePath()
            loop.move(to: .zero)
            loop.addCurve(to: CGPoint(x: side * width, y: -height * 0.35), control1: CGPoint(x: side * width * 0.35, y: -height * 0.9),
                          control2: CGPoint(x: side * width, y: -height * 1.1))
            loop.addCurve(to: CGPoint(x: side * width, y: height * 0.35), control1: CGPoint(x: side * width * 0.92, y: 0),
                          control2: CGPoint(x: side * width * 0.92, y: 0))
            loop.addCurve(to: .zero, control1: CGPoint(x: side * width, y: height * 1.1),
                          control2: CGPoint(x: side * width * 0.35, y: height * 0.9))
            loop.closeSubpath()
            fillAndEdge(ctx, loop, fill: cloth, edge: shade, width: 1.1)
        }
        ctx.setFillColor(rgb(shade))
        ctx.fillEllipse(in: CGRect(x: -height * 0.42, y: -height * 0.48, width: height * 0.84, height: height * 0.96))
    }

    private static func fish(_ ctx: CGContext) {
        let tail = CGMutablePath()
        tail.addLines(between: [CGPoint(x: 6.5, y: 0), CGPoint(x: 13.5, y: -4.8), CGPoint(x: 11.8, y: 0), CGPoint(x: 13.5, y: 4.8)])
        tail.closeSubpath()
        fillAndEdge(ctx, tail, fill: 0xA9C6D8, edge: 0x4B6B80, width: 1.1)
        let body = CGMutablePath()
        body.move(to: CGPoint(x: -10, y: 0))
        body.addCurve(to: CGPoint(x: 8, y: 0), control1: CGPoint(x: -5, y: -6.5), control2: CGPoint(x: 4, y: -5.5))
        body.addCurve(to: CGPoint(x: -10, y: 0), control1: CGPoint(x: 4, y: 5.5), control2: CGPoint(x: -5, y: 6.5))
        body.closeSubpath()
        fillAndEdge(ctx, body, fill: 0xA9C6D8, edge: 0x4B6B80, width: 1.1)
        let gill = CGMutablePath()
        gill.move(to: CGPoint(x: -4.1, y: -3.2))
        gill.addQuadCurve(to: CGPoint(x: -4.1, y: 3.2), control: CGPoint(x: -1.2, y: 0))
        ctx.addPath(gill)
        ctx.strokePath()
        dot(ctx, 0x24333D, -7.2, -1, 1)
    }

    private static func bell(_ ctx: CGContext) {
        dot(ctx, 0x8A5A14, 0, 0, 6.6)
        dot(ctx, 0xF2C14E, 0, 0, 5.6)
        ctx.setStrokeColor(rgb(0x8A5A14))
        ctx.setLineWidth(1.2)
        ctx.setLineCap(.butt)
        ctx.move(to: CGPoint(x: -5.4, y: 0.8))
        ctx.addLine(to: CGPoint(x: 5.4, y: 0.8))
        ctx.move(to: CGPoint(x: 0, y: 1.6))
        ctx.addLine(to: CGPoint(x: 0, y: 5.2))
        ctx.strokePath()
        dot(ctx, 0xFFF0C2, -2, -2.6, 1.3)
    }

    /// A collar that thins out toward the sides, so it needs no exact match with the cat's outline.
    private static func collar(_ ctx: CGContext) {
        let band = CGMutablePath()
        band.move(to: CGPoint(x: -38, y: -9))
        band.addCurve(to: CGPoint(x: 38, y: -9), control1: CGPoint(x: -24, y: 1.5), control2: CGPoint(x: 24, y: 1.5))
        band.addCurve(to: CGPoint(x: -38, y: -9), control1: CGPoint(x: 25, y: 7.5), control2: CGPoint(x: -25, y: 7.5))
        band.closeSubpath()
        ctx.setFillColor(rgb(0xD8433B))
        ctx.addPath(band)
        ctx.fillPath()
        placed(ctx, CGPoint(x: 0, y: 7), 0) { bell(ctx) }
    }

    private static func placed(_ ctx: CGContext, _ at: CGPoint, _ degrees: CGFloat, scale: CGFloat = 1, _ draw: () -> Void) {
        ctx.saveGState()
        ctx.translateBy(x: at.x, y: at.y)
        ctx.rotate(by: degrees * .pi / 180)
        ctx.scaleBy(x: scale, y: scale)
        draw()
        ctx.restoreGState()
    }

    private static func unturned(_ x: CGFloat, _ y: CGFloat) -> CGPoint { CGPoint(x: x, y: y) }

    /// Draws what the cat wears. Call with the context origin at the head centre and the head tilt
    /// applied. `at` places points of the unturned head; `top` and `neck` move the anchors for 呆猫.
    private static func wear(_ ctx: CGContext, _ p: CatPhysics, at place: (CGFloat, CGFloat) -> CGPoint,
                             top: CGFloat, neck: CGFloat, spread: CGFloat) {
        let item = p.accessory
        // Holiday clothes and headphones come first. From behind only a crown still shows.
        if item == .bell || item == .bowTie {
            if Outfits.onNeck(p) || p.washLift > 0.02 { return }
        } else if Outfits.onHead(p) || p.headphones > 0.015 {
            return
        }
        if p.turn > 0.35 && item != .crown && item != .flowerCrown { return }
        switch item {
        case .none: break
        case .crown: placed(ctx, place(0, -32 + top), 0) { crown(ctx) }
        case .flowerCrown: flowerCrown(ctx) { x, y in place(x * spread, y + top) }
        case .earBow: placed(ctx, place(23 * spread, -26 + top * 0.6), 24) { bow(ctx, cloth: 0xF08CA0, shade: 0xB9506A, width: 12, height: 7.5) }
        case .fishClip: placed(ctx, place(-22 * spread, -25 + top * 0.6), -28) { fish(ctx) }
        case .bell: placed(ctx, CGPoint(x: 0, y: 42 + neck), 0) { collar(ctx) }
        case .bowTie: placed(ctx, CGPoint(x: 0, y: 44 + neck), 0) { bow(ctx, cloth: 0xD8433B, shade: 0x8E2722, width: 16, height: 7) }
        }
    }

    /// The drawn cats: follows the crown as the head turns, nods and puffs up from behind.
    static func wearOnCat(_ ctx: CGContext, head: CGPoint, _ p: CatPhysics) {
        guard p.accessory != .none else { return }
        let back = CatPhysics.ease((p.turn - 0.43) / 0.37)
        let fullness = back * (0.44 + 0.56 * CatPhysics.ease(p.furPuff))
        let shiftX = p.headYaw.value * 4, shiftY = p.headPitch.value * 2 - 6 * fullness
        ctx.saveGState()
        ctx.translateBy(x: head.x, y: head.y)
        ctx.rotate(by: p.headTilt.value)
        wear(ctx, p, at: { x, y in CGPoint(x: x + shiftX, y: y + shiftY) }, top: 0, neck: 0, spread: 1)
        ctx.restoreGState()
    }

    /// 呆猫, whose hood is larger than the other cats' heads.
    static func wearOnHood(_ ctx: CGContext, _ p: CatPhysics) {
        wear(ctx, p, at: unturned, top: -9, neck: 7, spread: 1.18)
    }

    /// The reward on its own, about 26 units wide, for the achievements page.
    static func icon(_ ctx: CGContext, _ item: Accessory) {
        switch item {
        case .none: break
        case .crown: placed(ctx, CGPoint(x: 0, y: 2), 0, scale: 0.72) { crown(ctx) }
        case .flowerCrown: placed(ctx, CGPoint(x: 0, y: 9), 0, scale: 0.40) { flowerCrown(ctx, at: unturned) }
        case .earBow: placed(ctx, .zero, 0, scale: 0.9) { bow(ctx, cloth: 0xF08CA0, shade: 0xB9506A, width: 12, height: 7.5) }
        case .fishClip: placed(ctx, .zero, -20, scale: 0.85) { fish(ctx) }
        case .bell: placed(ctx, .zero, 0, scale: 1.35) { bell(ctx) }
        case .bowTie: placed(ctx, .zero, 0, scale: 0.72) { bow(ctx, cloth: 0xD8433B, shade: 0x8E2722, width: 16, height: 7) }
        }
    }

    /// Paw print for achievements without a reward.
    static func paw(_ ctx: CGContext, _ color: NSColor) {
        ctx.setFillColor(color.cgColor)
        ctx.fillEllipse(in: CGRect(x: -5, y: -0.5, width: 10, height: 8))
        for (x, y, radius) in [(-6.2, -2.6, 2.1), (-2.3, -5.8, 2.3), (2.3, -5.8, 2.3), (6.2, -2.6, 2.1)] as [(CGFloat, CGFloat, CGFloat)] {
            ctx.fillEllipse(in: CGRect(x: x - radius, y: y - radius, width: radius * 2, height: radius * 2))
        }
    }
}
