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
inline bool onNeck(const CatPhysics&) { return false; }

/// Draws the hat with the middle of its brim at the origin. `side` is where the tip hangs:
/// 1 for the viewer's left, -1 for the right, in between while the cat turns around.
inline void santaHat(Gdiplus::Graphics& g, float side, float sway) {
    using namespace Gdiplus;
    const float k = (1.0f + side) * 0.5f;
    const float upright = 15.0f * (1.0f - std::abs(side));
    const PointF tip(-29.0f * side + sway, -12.0f - upright);
    // The outer edge climbs over the bend; the inner edge runs back under it. Turning swaps them.
    const PointF outer[] = {{18, 0}, {18, -19}, {4, -38}, {-12, -34}, {-22, -31.5f}, {-28, -23}};
    const PointF inner[] = {{18, 0}, {18, -7}, {16, -13}, {16, -18}, {19, -21}, {24, -20}};
    PointF right[6], left[6];
    for (int i = 0; i < 6; ++i) {
        right[i] = {outer[i].X * k + inner[i].X * (1 - k), outer[i].Y * k + inner[i].Y * (1 - k)};
        left[i] = {-inner[i].X * k - outer[i].X * (1 - k), inner[i].Y * k + outer[i].Y * (1 - k)};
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

/// Call with the graphics origin at the head centre and the head tilt applied.
inline void wear(Gdiplus::Graphics& g, const CatPhysics& p, float crownY, float scale, float yawShift = 0.0f) {
    if (!onHead(p)) return;
    const auto state = g.Save();
    g.TranslateTransform(yawShift, crownY);
    g.ScaleTransform(scale, scale);
    santaHat(g, std::cos(p.turnAway() * 3.14159265f), 1.1f * std::sin(p.time * 1.7f));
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
