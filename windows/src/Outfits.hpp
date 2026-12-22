#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cmath>
#include "CatPhysics.hpp"

/// Seasonal clothes, drawn over the finished head. Keep in step with Sources/Outfits.swift.
namespace Outfits {

/// Whether a holiday outfit already takes this spot, so nothing else should be drawn there.
inline bool onHead(const CatPhysics& p) { return p.outfit == season::Outfit::SantaHat; }
inline bool onNeck(const CatPhysics& p) { return p.outfit == season::Outfit::RedScarf; }

/// How far the pompom or the scarf's end is from its rest: the swing from CatPhysics plus a light
/// breeze. `roll` is how far the wearer is rolled over, in radians.
inline Pt sway(const CatPhysics& p, float roll = 0.0f) {
    const Pt swing = p.dangle().offset();
    const float c = std::cos(roll), s = std::sin(roll);
    return {swing.x * c + swing.y * s + 1.1f * std::sin(p.time * 1.7f), swing.y * c - swing.x * s};
}

/// Draws the hat with the middle of its brim at the origin. `side` is where the tip hangs:
/// 1 for the viewer's left, -1 for the right, in between while the cat turns around.
inline void santaHat(Gdiplus::Graphics& g, float side, Pt sway) {
    using namespace Gdiplus;
    const float k = (1.0f + side) * 0.5f;
    const float upright = 15.0f * (1.0f - std::abs(side));
    const PointF tip(-29.0f * side + sway.x, -12.0f - upright + sway.y);
    // The outer edge climbs over the bend; the inner edge runs back under it. Turning swaps them.
    const PointF outer[] = {{18, 0}, {18, -19}, {4, -38}, {-12, -34}, {-22, -31.5f}, {-28, -23}};
    const PointF inner[] = {{18, 0}, {18, -7}, {16, -13}, {16, -18}, {19, -21}, {24, -20}};
    // The felt bends more towards the tip, and the brim stays put.
    const float bend[] = {0, 0, 0.12f, 0.35f, 0.62f, 0.9f};
    PointF right[6], left[6];
    for (int i = 0; i < 6; ++i) {
        right[i] = {outer[i].X * k + inner[i].X * (1 - k), outer[i].Y * k + inner[i].Y * (1 - k)};
        left[i] = {-inner[i].X * k - outer[i].X * (1 - k), inner[i].Y * k + outer[i].Y * (1 - k)};
        const PointF pull(sway.x * bend[i], sway.y * bend[i]);
        right[i] = right[i] + pull;
        left[i] = left[i] + pull;
    }

    const auto state = g.Save();
    g.RotateTransform(-6.0f * side);
    GraphicsPath cone;
    cone.AddBezier(right[0], right[1], right[2], right[3]);
    cone.AddBezier(right[3], right[4], right[5], tip);
    cone.AddBezier(tip, left[5], left[4], left[3]);
    cone.AddBezier(left[3], left[2], left[1], left[0]);
    cone.CloseFigure();
    LinearGradientBrush felt(PointF(0, -38), PointF(0, 4), Color(255, 222, 62, 66), Color(255, 176, 30, 42));
    felt.SetWrapMode(WrapModeTileFlipXY);
    g.FillPath(&felt, &cone);
    Pen seam(Color(255, 142, 22, 34), 1.1f);
    seam.SetLineJoin(LineJoinRound);
    g.DrawPath(&seam, &cone);

    // Shadow first, then white wool, so the trim also reads on the pale coats.
    const Color shade(255, 205, 201, 199), wool(255, 252, 250, 245);
    for (bool edge : {true, false}) {
        const float grow = edge ? 0.9f : 0.0f;
        SolidBrush brush(edge ? shade : wool);
        for (int i = -4; i <= 4; ++i) {
            const float x = i * 4.7f, r = (i % 2 == 0 ? 5.6f : 5.0f) + grow, y = 0.19f * i * i;
            g.FillEllipse(&brush, x - r, y - r, 2 * r, 2 * r);
        }
        const float r = 6.4f + grow;
        g.FillEllipse(&brush, tip.X - r, tip.Y + 3.0f - r, 2 * r, 2 * r);
    }
    g.Restore(state);
}

/// Draws a scarf hanging in a curve from (-halfWidth, 0) to (halfWidth, 0), with one end in front.
/// `front` fades that end and the knot out as the cat turns its back.
inline void redScarf(Gdiplus::Graphics& g, float halfWidth, float dip, float front, Pt sway) {
    using namespace Gdiplus;
    const Color dark(255, 150, 20, 32), red(255, 212, 42, 48), gold(255, 244, 196, 92);
    auto round = [](Pen& pen) {
        pen.SetStartCap(LineCapRound);
        pen.SetEndCap(LineCapRound);
        pen.SetLineJoin(LineJoinRound);
    };
    const float knotX = -halfWidth * 0.42f, knotY = dip * 0.66f;
    if (front > 0.05f) {
        const auto state = g.Save();
        g.TranslateTransform(knotX, knotY);
        g.RotateTransform(7.0f - std::atan(sway.x / 31.0f) * 57.2957795f);
        g.ScaleTransform(front, 1.0f + sway.y * 0.012f);
        const PointF end[] = {{-6.0f, 0}, {6.0f, 0}, {8.0f, 31.0f}, {-8.0f, 31.0f}};
        SolidBrush cloth(red), trim(gold);
        Pen edge(dark, 1.2f), fringe(red, 2.2f);
        round(edge);
        round(fringe);
        for (float x : {-6.4f, -2.2f, 2.2f, 6.4f}) g.DrawLine(&fringe, x, 31.0f, x * 1.06f, 36.0f);
        g.FillPolygon(&cloth, end, 4);
        g.DrawPolygon(&edge, end, 4);
        const PointF stripe[] = {{-7.2f, 22.0f}, {7.2f, 22.0f}, {7.5f, 26.0f}, {-7.5f, 26.0f}};
        g.FillPolygon(&trim, stripe, 4);
        g.Restore(state);
    }
    const PointF a(-halfWidth, 0), b(-halfWidth * 0.55f, dip * 1.3f), c(halfWidth * 0.55f, dip * 1.3f), d(halfWidth, 0);
    Pen shadow(dark, 14.4f), wool(red, 12.2f), fold(dark, 1.1f);
    round(shadow);
    round(wool);
    round(fold);
    g.DrawBezier(&shadow, a, b, c, d);
    g.DrawBezier(&wool, a, b, c, d);
    g.DrawBezier(&fold, PointF(a.X + 3, a.Y + 1), PointF(b.X, b.Y + 1), PointF(c.X, c.Y + 1), PointF(d.X - 3, d.Y + 1));
    if (front > 0.05f) {
        SolidBrush knot(red);
        Pen edge(dark, 1.2f);
        const float w = 15.0f * front;
        g.FillEllipse(&knot, knotX - w * 0.5f, knotY - 7.5f, w, 15.0f);
        g.DrawEllipse(&edge, knotX - w * 0.5f, knotY - 7.5f, w, 15.0f);
    }
}

/// The drawn cats: wraps the neck under the chin. Draw before the front paws.
inline void wearOnNeck(Gdiplus::Graphics& g, Pt head, const CatPhysics& p) {
    if (!onNeck(p)) return;
    const float turn = p.turnAway(), profile = std::sin(turn * 3.14159265f);
    const float back = CatPhysics::ease((turn - 0.43f) / 0.37f);
    const float fullness = back * (0.44f + 0.56f * CatPhysics::ease(p.furPuff()));
    const auto state = g.Save();
    g.TranslateTransform(head.x - profile * 6.0f, head.y + 36.0f);
    g.RotateTransform((p.headTilt.value * 0.5f + p.bodyTilt.value * 0.5f) * 57.2957795f);
    redScarf(g, 41.0f + 7.0f * fullness - 6.0f * profile, 13.0f - 6.0f * back,
             1.0f - CatPhysics::ease(turn / 0.45f), sway(p));
    g.Restore(state);
}

/// Call with the graphics origin at the head centre and the head tilt applied.
inline void wear(Gdiplus::Graphics& g, const CatPhysics& p, float crownY, float scale, float yawShift = 0.0f,
                 float roll = 0.0f) {
    if (!onHead(p)) return;
    const auto state = g.Save();
    g.TranslateTransform(yawShift, crownY);
    g.ScaleTransform(scale, scale);
    santaHat(g, std::cos(p.turnAway() * 3.14159265f), sway(p, roll));
    g.Restore(state);
}

/// The drawn cats: follows the crown as the head turns, nods and puffs up from behind.
inline void wearOnHead(Gdiplus::Graphics& g, Pt head, const CatPhysics& p) {
    if (!onHead(p)) return;
    const float back = CatPhysics::ease((p.turnAway() - 0.43f) / 0.37f);
    const float fullness = back * (0.44f + 0.56f * CatPhysics::ease(p.furPuff()));
    const auto state = g.Save();
    g.TranslateTransform(head.x, head.y);
    g.RotateTransform(p.headTilt.value * 57.2957795f);
    wear(g, p, -28.0f + p.headPitch.value * 2.0f - 6.0f * fullness, 1.0f, p.headYaw.value * 4.0f);
    g.Restore(state);
}

} // namespace Outfits
