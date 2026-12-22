import AppKit

/// Seasonal clothes, drawn over the finished head. Keep in step with windows/src/Outfits.hpp.
enum Outfits {
    /// Whether a holiday outfit already takes this spot, so nothing else should be drawn there.
    static func onHead(_ p: CatPhysics) -> Bool { p.outfit == .santaHat }
    static func onNeck(_ p: CatPhysics) -> Bool { p.outfit == .redScarf }

    private static let rgb = CGColorSpaceCreateDeviceRGB()
    private static let felt = CGGradient(colorSpace: rgb, colorComponents: [
        222 / 255.0, 62 / 255.0, 66 / 255.0, 1, 176 / 255.0, 30 / 255.0, 42 / 255.0, 1
    ], locations: [0, 1], count: 2)!

    /// How far the pompom or the scarf's end is from its rest: the swing from CatPhysics plus a light
    /// breeze. `roll` is how far the wearer is rolled over, in radians.
    static func sway(_ p: CatPhysics, roll: CGFloat = 0) -> CGPoint {
        let swing = p.dangle.offset
        let c = cos(roll), s = sin(roll)
        return CGPoint(x: swing.x * c + swing.y * s + 1.1 * sin(p.time * 1.7), y: swing.y * c - swing.x * s)
    }

    /// Draws the hat with the middle of its brim at the origin. `side` is where the tip hangs:
    /// 1 for the viewer's left, -1 for the right, in between while the cat turns around.
    static func santaHat(_ ctx: CGContext, side: CGFloat, sway: CGPoint) {
        let k = (1 + side) * 0.5
        let upright = 15 * (1 - abs(side))
        let tip = CGPoint(x: -29 * side + sway.x, y: -12 - upright + sway.y)
        // The outer edge climbs over the bend; the inner edge runs back under it. Turning swaps them.
        let outer: [(CGFloat, CGFloat)] = [(18, 0), (18, -19), (4, -38), (-12, -34), (-22, -31.5), (-28, -23)]
        let inner: [(CGFloat, CGFloat)] = [(18, 0), (18, -7), (16, -13), (16, -18), (19, -21), (24, -20)]
        // The felt bends more towards the tip, and the brim stays put.
        let bend: [CGFloat] = [0, 0, 0.12, 0.35, 0.62, 0.9]
        var right: [CGPoint] = [], left: [CGPoint] = []
        for (n, amount) in bend.enumerated() {
            let o = outer[n], i = inner[n]
            let pullX = sway.x * amount, pullY = sway.y * amount
            right.append(CGPoint(x: o.0 * k + i.0 * (1 - k) + pullX, y: o.1 * k + i.1 * (1 - k) + pullY))
            left.append(CGPoint(x: pullX - i.0 * k - o.0 * (1 - k), y: i.1 * k + o.1 * (1 - k) + pullY))
        }

        ctx.saveGState()
        ctx.rotate(by: -6 * side * .pi / 180)
        let cone = CGMutablePath()
        cone.move(to: right[0])
        cone.addCurve(to: right[3], control1: right[1], control2: right[2])
        cone.addCurve(to: tip, control1: right[4], control2: right[5])
        cone.addCurve(to: left[3], control1: left[5], control2: left[4])
        cone.addCurve(to: left[0], control1: left[2], control2: left[1])
        cone.closeSubpath()
        ctx.saveGState()
        ctx.addPath(cone)
        ctx.clip()
        ctx.drawLinearGradient(felt, start: CGPoint(x: 0, y: -38), end: CGPoint(x: 0, y: 4),
                               options: [.drawsBeforeStartLocation, .drawsAfterEndLocation])
        ctx.restoreGState()
        ctx.setStrokeColor(red: 142/255, green: 22/255, blue: 34/255, alpha: 1)
        ctx.setLineWidth(1.1)
        ctx.setLineJoin(.round)
        ctx.addPath(cone)
        ctx.strokePath()

        // Shadow first, then white wool, so the trim also reads on the pale coats.
        for edge in [true, false] {
            let grow: CGFloat = edge ? 0.9 : 0
            if edge { ctx.setFillColor(red: 205/255, green: 201/255, blue: 199/255, alpha: 1) }
            else { ctx.setFillColor(red: 252/255, green: 250/255, blue: 245/255, alpha: 1) }
            for i in -4...4 {
                let x = CGFloat(i) * 4.7, y = 0.19 * CGFloat(i * i)
                let r: CGFloat = (i % 2 == 0 ? 5.6 : 5.0) + grow
                ctx.fillEllipse(in: CGRect(x: x - r, y: y - r, width: 2 * r, height: 2 * r))
            }
            let r = 6.4 + grow
            ctx.fillEllipse(in: CGRect(x: tip.x - r, y: tip.y + 3 - r, width: 2 * r, height: 2 * r))
        }
        ctx.restoreGState()
    }

    /// Draws a scarf hanging in a curve from (-halfWidth, 0) to (halfWidth, 0), with one end in front.
    /// `front` fades that end and the knot out as the cat turns its back.
    static func redScarf(_ ctx: CGContext, halfWidth: CGFloat, dip: CGFloat, front: CGFloat, sway: CGPoint) {
        let dark = CGColor(colorSpace: rgb, components: [150 / 255.0, 20 / 255.0, 32 / 255.0, 1])!
        let red = CGColor(colorSpace: rgb, components: [212 / 255.0, 42 / 255.0, 48 / 255.0, 1])!
        let gold = CGColor(colorSpace: rgb, components: [244 / 255.0, 196 / 255.0, 92 / 255.0, 1])!
        ctx.saveGState()
        ctx.setLineCap(.round)
        ctx.setLineJoin(.round)
        let knotX = -halfWidth * 0.42, knotY = dip * 0.66
        if front > 0.05 {
            ctx.saveGState()
            ctx.translateBy(x: knotX, y: knotY)
            ctx.rotate(by: 7 * .pi / 180 - atan(sway.x / 31))
            ctx.scaleBy(x: front, y: 1 + sway.y * 0.012)
            ctx.setStrokeColor(red)
            ctx.setLineWidth(2.2)
            for x: CGFloat in [-6.4, -2.2, 2.2, 6.4] {
                ctx.move(to: CGPoint(x: x, y: 31))
                ctx.addLine(to: CGPoint(x: x * 1.06, y: 36))
            }
            ctx.strokePath()
            let end = CGMutablePath()
            end.addLines(between: [CGPoint(x: -6, y: 0), CGPoint(x: 6, y: 0), CGPoint(x: 8, y: 31), CGPoint(x: -8, y: 31)])
            end.closeSubpath()
            ctx.setFillColor(red)
            ctx.addPath(end)
            ctx.fillPath()
            ctx.setStrokeColor(dark)
            ctx.setLineWidth(1.2)
            ctx.addPath(end)
            ctx.strokePath()
            ctx.setFillColor(gold)
            ctx.addLines(between: [CGPoint(x: -7.2, y: 22), CGPoint(x: 7.2, y: 22), CGPoint(x: 7.5, y: 26), CGPoint(x: -7.5, y: 26)])
            ctx.fillPath()
            ctx.restoreGState()
        }
        func band(_ color: CGColor, _ width: CGFloat, inset: CGFloat, lower: CGFloat) {
            ctx.setStrokeColor(color)
            ctx.setLineWidth(width)
            ctx.move(to: CGPoint(x: -halfWidth + inset, y: lower))
            ctx.addCurve(to: CGPoint(x: halfWidth - inset, y: lower),
                         control1: CGPoint(x: -halfWidth * 0.55, y: dip * 1.3 + lower),
                         control2: CGPoint(x: halfWidth * 0.55, y: dip * 1.3 + lower))
            ctx.strokePath()
        }
        band(dark, 14.4, inset: 0, lower: 0)
        band(red, 12.2, inset: 0, lower: 0)
        band(dark, 1.1, inset: 3, lower: 1)
        if front > 0.05 {
            let w = 15 * front
            let knot = CGRect(x: knotX - w * 0.5, y: knotY - 7.5, width: w, height: 15)
            ctx.setFillColor(red)
            ctx.fillEllipse(in: knot)
            ctx.setStrokeColor(dark)
            ctx.setLineWidth(1.2)
            ctx.strokeEllipse(in: knot)
        }
        ctx.restoreGState()
    }

    /// The drawn cats: wraps the neck under the chin.
    static func wearOnNeck(_ ctx: CGContext, head: CGPoint, _ p: CatPhysics) {
        guard onNeck(p) else { return }
        let profile = sin(p.turn * .pi)
        let back = CatPhysics.ease((p.turn - 0.43) / 0.37)
        let fullness = back * (0.44 + 0.56 * CatPhysics.ease(p.furPuff))
        ctx.saveGState()
        ctx.translateBy(x: head.x - profile * 6, y: head.y + 36)
        ctx.rotate(by: p.headTilt.value * 0.5 + p.bodyTilt.value * 0.5)
        redScarf(ctx, halfWidth: 41 + 7 * fullness - 6 * profile, dip: 13 - 6 * back,
                 front: 1 - CatPhysics.ease(p.turn / 0.45), sway: sway(p))
        ctx.restoreGState()
    }

    /// Call with the context origin at the head centre and the head tilt applied.
    static func wear(_ ctx: CGContext, _ p: CatPhysics, crownY: CGFloat, scale: CGFloat, yawShift: CGFloat = 0,
                     roll: CGFloat = 0) {
        guard onHead(p) else { return }
        ctx.saveGState()
        ctx.translateBy(x: yawShift, y: crownY)
        ctx.scaleBy(x: scale, y: scale)
        santaHat(ctx, side: cos(p.turn * .pi), sway: sway(p, roll: roll))
        ctx.restoreGState()
    }

    /// The drawn cats: follows the crown as the head turns, nods and puffs up from behind.
    static func wearOnHead(_ ctx: CGContext, head: CGPoint, _ p: CatPhysics) {
        guard onHead(p) else { return }
        let back = CatPhysics.ease((p.turn - 0.43) / 0.37)
        let fullness = back * (0.44 + 0.56 * CatPhysics.ease(p.furPuff))
        ctx.saveGState()
        ctx.translateBy(x: head.x, y: head.y)
        ctx.rotate(by: p.headTilt.value)
        wear(ctx, p, crownY: -28 + p.headPitch.value * 2 - 6 * fullness, scale: 1, yawShift: p.headYaw.value * 4)
        ctx.restoreGState()
    }
}
