#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cmath>
#include "CatPhysics.hpp"
#include "Outfits.hpp"
#include "Progress.hpp"

// The wearable rewards. Each shape is drawn around its own origin so the cat and the achievements
// page share it. Coordinates match Sources/ProgressArt.swift; change both together.
namespace ProgressArt {
using progress::Accessory;

inline Gdiplus::Color rgb(unsigned int hex, float alpha = 1.0f) {
    return Gdiplus::Color((BYTE)(255.0f * alpha + 0.5f), (hex >> 16) & 255, (hex >> 8) & 255, hex & 255);
}

inline void dot(Gdiplus::Graphics& g, unsigned int hex, float x, float y, float radius) {
    Gdiplus::SolidBrush brush(rgb(hex));
    g.FillEllipse(&brush, x - radius, y - radius, radius * 2, radius * 2);
}

inline void crown(Gdiplus::Graphics& g) {
    using namespace Gdiplus;
    const PointF points[] = {{-13, 6}, {-15, -7}, {-7.5f, -1}, {0, -11}, {7.5f, -1}, {15, -7}, {13, 6}};
    GraphicsPath shape;
    shape.AddLines(points, 7);
    shape.CloseFigure();
    SolidBrush gold(rgb(0xF2C14E)), band(rgb(0xD99A2B));
    Pen edge(rgb(0x8A5A14), 1.2f);
    edge.SetLineJoin(LineJoinRound);
    g.FillPath(&gold, &shape);
    g.FillRectangle(&band, -13.4f, 2.2f, 26.8f, 3.8f);
    g.DrawPath(&edge, &shape);
    dot(g, 0xD8433B, 0, -11, 2.2f);
    dot(g, 0x5AA9E6, -15, -7, 1.8f);
    dot(g, 0x5AA9E6, 15, -7, 1.8f);
}

inline void flower(Gdiplus::Graphics& g, float x, float y, float size, unsigned int petal) {
    for (int i = 0; i < 5; ++i) {
        const float angle = i * 1.2566371f - 1.5707963f;
        dot(g, petal, x + std::cos(angle) * size * 0.62f, y + std::sin(angle) * size * 0.62f, size * 0.52f);
    }
    dot(g, 0xF2C14E, x, y, size * 0.42f);
}

/// `at` maps a point on the unturned head to where it appears once the head has turned.
template <class Place>
void flowerCrown(Gdiplus::Graphics& g, Place at) {
    using namespace Gdiplus;
    constexpr float xs[] = {-30, -20.5f, -10.5f, 0, 10.5f, 20.5f, 30};
    constexpr float ys[] = {-15, -22.5f, -26.5f, -28, -26.5f, -22.5f, -15};
    constexpr unsigned int petals[] = {0xF6F1E4, 0xF08CA0, 0xF6F1E4, 0xF3A65A, 0xF6F1E4, 0xF08CA0, 0xF6F1E4};
    PointF points[7];
    for (int i = 0; i < 7; ++i) points[i] = at(xs[i], ys[i]);
    Pen vine(rgb(0x5E9B57), 3.2f);
    vine.SetStartCap(LineCapRound);
    vine.SetEndCap(LineCapRound);
    g.DrawCurve(&vine, points, 7);
    for (int i = 0; i < 7; ++i) flower(g, points[i].X, points[i].Y, i % 2 ? 6.4f : 5.4f, petals[i]);
}

/// Used for the bow on the ear and, wider and flatter, for the bow tie.
inline void bow(Gdiplus::Graphics& g, unsigned int cloth, unsigned int shade, float width, float height) {
    using namespace Gdiplus;
    SolidBrush fill(rgb(cloth)), knot(rgb(shade));
    Pen edge(rgb(shade), 1.1f);
    edge.SetLineJoin(LineJoinRound);
    for (float side : {-1.0f, 1.0f}) {
        GraphicsPath loop;
        loop.AddBezier(0.0f, 0.0f, side * width * 0.35f, -height * 0.9f, side * width, -height * 1.1f, side * width, -height * 0.35f);
        loop.AddBezier(side * width, -height * 0.35f, side * width * 0.92f, 0.0f, side * width * 0.92f, 0.0f, side * width, height * 0.35f);
        loop.AddBezier(side * width, height * 0.35f, side * width, height * 1.1f, side * width * 0.35f, height * 0.9f, 0.0f, 0.0f);
        loop.CloseFigure();
        g.FillPath(&fill, &loop);
        g.DrawPath(&edge, &loop);
    }
    g.FillEllipse(&knot, -height * 0.42f, -height * 0.48f, height * 0.84f, height * 0.96f);
}

inline void fish(Gdiplus::Graphics& g) {
    using namespace Gdiplus;
    GraphicsPath body, tail;
    body.AddBezier(-10.0f, 0.0f, -5.0f, -6.5f, 4.0f, -5.5f, 8.0f, 0.0f);
    body.AddBezier(8.0f, 0.0f, 4.0f, 5.5f, -5.0f, 6.5f, -10.0f, 0.0f);
    const PointF fin[] = {{6.5f, 0}, {13.5f, -4.8f}, {11.8f, 0}, {13.5f, 4.8f}};
    tail.AddPolygon(fin, 4);
    SolidBrush silver(rgb(0xA9C6D8));
    Pen edge(rgb(0x4B6B80), 1.1f);
    edge.SetLineJoin(LineJoinRound);
    g.FillPath(&silver, &tail);
    g.DrawPath(&edge, &tail);
    g.FillPath(&silver, &body);
    g.DrawPath(&edge, &body);
    g.DrawArc(&edge, -7.5f, -3.4f, 5.0f, 6.8f, -70, 140);
    dot(g, 0x24333D, -7.2f, -1.0f, 1.0f);
}

inline void bell(Gdiplus::Graphics& g) {
    using namespace Gdiplus;
    dot(g, 0x8A5A14, 0, 0, 6.6f);
    dot(g, 0xF2C14E, 0, 0, 5.6f);
    Pen slit(rgb(0x8A5A14), 1.2f);
    g.DrawLine(&slit, -5.4f, 0.8f, 5.4f, 0.8f);
    g.DrawLine(&slit, 0.0f, 1.6f, 0.0f, 5.2f);
    dot(g, 0xFFF0C2, -2.0f, -2.6f, 1.3f);
}

/// A collar that thins out toward the sides, so it needs no exact match with the cat's outline.
inline void collar(Gdiplus::Graphics& g) {
    using namespace Gdiplus;
    GraphicsPath band;
    band.AddBezier(-38.0f, -9.0f, -24.0f, 1.5f, 24.0f, 1.5f, 38.0f, -9.0f);
    band.AddBezier(38.0f, -9.0f, 25.0f, 7.5f, -25.0f, 7.5f, -38.0f, -9.0f);
    SolidBrush cloth(rgb(0xD8433B));
    g.FillPath(&cloth, &band);
    const auto state = g.Save();
    g.TranslateTransform(0, 7);
    bell(g);
    g.Restore(state);
}

template <class Draw>
void placed(Gdiplus::Graphics& g, Gdiplus::PointF at, float degrees, Draw draw) {
    const auto state = g.Save();
    g.TranslateTransform(at.X, at.Y);
    g.RotateTransform(degrees);
    draw();
    g.Restore(state);
}

inline Gdiplus::PointF unturned(float x, float y) { return {x, y}; }

/// Draws what the cat wears. Call with the graphics origin at the head centre and the head tilt
/// applied. `at` places points of the unturned head; `top` and `neck` move the anchors for 呆猫.
template <class Place>
void wear(Gdiplus::Graphics& g, const CatPhysics& p, Place at, float top, float neck, float spread) {
    const Accessory item = p.accessory;
    const bool onNeck = item == Accessory::Bell || item == Accessory::BowTie;
    // Holiday clothes and headphones come first. From behind only a crown still shows.
    if (onNeck ? Outfits::onNeck(p) || p.washLift() > 0.02f : Outfits::onHead(p) || p.headphones() > 0.015f) return;
    if (p.turnAway() > 0.35f && item != Accessory::Crown && item != Accessory::FlowerCrown) return;
    switch (item) {
        case Accessory::None: break;
        case Accessory::Crown: placed(g, at(0, -32.0f + top), 0, [&] { crown(g); }); break;
        case Accessory::FlowerCrown: flowerCrown(g, [&](float x, float y) { return at(x * spread, y + top); }); break;
        case Accessory::EarBow: placed(g, at(23.0f * spread, -26.0f + top * 0.6f), 24, [&] { bow(g, 0xF08CA0, 0xB9506A, 12, 7.5f); }); break;
        case Accessory::FishClip: placed(g, at(-22.0f * spread, -25.0f + top * 0.6f), -28, [&] { fish(g); }); break;
        case Accessory::Bell: placed(g, {0, 42.0f + neck}, 0, [&] { collar(g); }); break;
        case Accessory::BowTie: placed(g, {0, 44.0f + neck}, 0, [&] { bow(g, 0xD8433B, 0x8E2722, 16, 7.0f); }); break;
    }
}

/// The drawn cats: follows the crown as the head turns, nods and puffs up from behind.
inline void wearOnCat(Gdiplus::Graphics& g, Pt head, const CatPhysics& p) {
    if (p.accessory == Accessory::None) return;
    const float back = CatPhysics::ease((p.turnAway() - 0.43f) / 0.37f);
    const float fullness = back * (0.44f + 0.56f * CatPhysics::ease(p.furPuff()));
    const float shiftX = p.headYaw.value * 4.0f, shiftY = p.headPitch.value * 2.0f - 6.0f * fullness;
    const auto state = g.Save();
    g.TranslateTransform(head.x, head.y);
    g.RotateTransform(p.headTilt.value * 57.2957795f);
    wear(g, p, [&](float x, float y) { return Gdiplus::PointF(x + shiftX, y + shiftY); }, 0, 0, 1);
    g.Restore(state);
}

/// 呆猫, whose hood is larger than the other cats' heads.
inline void wearOnHood(Gdiplus::Graphics& g, const CatPhysics& p) { wear(g, p, unturned, -9, 7, 1.18f); }

/// The reward on its own, about 26 units wide, for the achievements page.
inline void icon(Gdiplus::Graphics& g, Accessory item) {
    const auto state = g.Save();
    switch (item) {
        case Accessory::None: break;
        case Accessory::Crown: g.TranslateTransform(0, 2); g.ScaleTransform(0.72f, 0.72f); crown(g); break;
        case Accessory::FlowerCrown: g.TranslateTransform(0, 9); g.ScaleTransform(0.40f, 0.40f); flowerCrown(g, unturned); break;
        case Accessory::EarBow: g.ScaleTransform(0.9f, 0.9f); bow(g, 0xF08CA0, 0xB9506A, 12, 7.5f); break;
        case Accessory::FishClip: g.RotateTransform(-20); g.ScaleTransform(0.85f, 0.85f); fish(g); break;
        case Accessory::Bell: g.ScaleTransform(1.35f, 1.35f); bell(g); break;
        case Accessory::BowTie: g.ScaleTransform(0.72f, 0.72f); bow(g, 0xD8433B, 0x8E2722, 16, 7.0f); break;
    }
    g.Restore(state);
}

/// Paw print for achievements without a reward.
inline void paw(Gdiplus::Graphics& g, Gdiplus::Color color) {
    Gdiplus::SolidBrush brush(color);
    g.FillEllipse(&brush, -5.0f, -0.5f, 10.0f, 8.0f);
    const auto toe = [&](float x, float y, float radius) { g.FillEllipse(&brush, x - radius, y - radius, radius * 2, radius * 2); };
    toe(-6.2f, -2.6f, 2.1f);
    toe(-2.3f, -5.8f, 2.3f);
    toe(2.3f, -5.8f, 2.3f);
    toe(6.2f, -2.6f, 2.1f);
}

} // namespace ProgressArt
