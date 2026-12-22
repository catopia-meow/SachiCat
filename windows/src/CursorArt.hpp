#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include "CatPhysics.hpp"
#include "CatRenderer.hpp"

// Draws the cat mouse pointers, one set per coat. Everything is laid out on a 32 x 32 grid, the
// size of a standard Windows pointer, so shapes stay chunky enough to read at that size.
// Windows only: macOS has no way to change the pointer outside the app's own windows.
namespace cursorart {

using Gdiplus::Color;
using Gdiplus::GraphicsPath;
using Gdiplus::PointF;

enum class Shape { Arrow, Help, AppStarting, Wait, Cross, IBeam, No, SizeNS, SizeWE, SizeNWSE, SizeNESW, SizeAll, Up, Hand };
constexpr int ShapeCount = 14;
constexpr float Grid = 32.0f;
constexpr int WagFrames = 16;

inline bool animated(Shape s) { return s == Shape::Wait || s == Shape::AppStarting; }
inline int frameCount(Shape s) { return animated(s) ? WagFrames : 1; }

/// The point that clicks, on the 32 grid.
inline PointF hotspot(Shape s) {
    switch (s) {
        case Shape::Arrow: case Shape::Help: case Shape::AppStarting: return {2.0f, 2.0f};
        case Shape::Hand: return {11.0f, 2.0f};
        case Shape::Up: return {16.0f, 2.0f};
        default: return {16.0f, 16.0f};
    }
}

struct Coat {
    unsigned fur, mark, paw, ear, edge; // edge: the ring that keeps the pointer visible on any background
    bool dopey;
};

inline Coat coatFor(CatCoatTheme theme) {
    switch (theme) {
        case CatCoatTheme::Siamese:     return {0xF1E7D5, 0x2D211B, 0x2D211B, 0x2D211B, 0x5A4336, false};
        case CatCoatTheme::Shorthair:   return {0xC2C5C1, 0x4A4C4E, 0xF2EEE4, 0xC2C5C1, 0x2B2C2E, false};
        case CatCoatTheme::OrangeWhite: return {0xE0A963, 0xB9803F, 0xF6F1E6, 0xE0A963, 0x5B3A1C, false};
        case CatCoatTheme::OrcaCat:     return {0x161618, 0xF3F2EE, 0xF3F2EE, 0x161618, 0xFFFFFF, false};
        case CatCoatTheme::DopeyCat:    return {0x6C82C6, 0x2F3F6B, 0xF8EDCB, 0x8A9EDD, 0x27305A, true};
        case CatCoatTheme::ClassicBlack: default: return {0x161618, 0x3A3A40, 0x161618, 0x161618, 0xFFFFFF, false};
    }
}

/// Every picture is drawn twice by the same code: first all outer shapes as a thick ring, then the
/// colours on top. That gives one clean outline around overlapping parts.
class Painter {
public:
    Painter(Gdiplus::Graphics& graphics, const Coat& c, Color eyes) : g(graphics), coat(c), eye(eyes) {}

    Gdiplus::Graphics& g;
    const Coat coat;
    const Color eye;
    unsigned edge = coat.edge;
    bool ring = true;

    static Color rgb(unsigned hex, BYTE a = 255) { return Color(a, (hex >> 16) & 255, (hex >> 8) & 255, hex & 255); }

    /// Part of the outer silhouette. `hex` fills it.
    void shape(const GraphicsPath& path, unsigned hex) {
        if (ring) {
            Gdiplus::Pen pen(rgb(edge), ringWidth * 2 / scale);
            pen.SetLineJoin(Gdiplus::LineJoinRound);
            g.DrawPath(&pen, &path);
        } else {
            Gdiplus::SolidBrush brush(rgb(hex));
            g.FillPath(&brush, &path);
        }
    }
    void stroke(const GraphicsPath& path, unsigned hex, float width) {
        Gdiplus::Pen pen(rgb(ring ? edge : hex), ring ? width + ringWidth * 2 / scale : width);
        pen.SetLineJoin(Gdiplus::LineJoinRound);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        g.DrawPath(&pen, &path);
    }
    /// White paws on a black cat would vanish inside the white ring, so they get a dark rim first.
    void pawRim(const GraphicsPath& path) {
        if (coat.edge == 0xFFFFFF && coat.paw != coat.fur) line(path, rgb(coat.fur), 1.7f / scale);
    }
    /// Inner details, skipped while the ring is drawn.
    void detail(const GraphicsPath& path, Color color) {
        if (ring) return;
        Gdiplus::SolidBrush brush(color);
        g.FillPath(&brush, &path);
    }
    void line(const GraphicsPath& path, Color color, float width) {
        if (ring) return;
        Gdiplus::Pen pen(color, width);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        pen.SetLineJoin(Gdiplus::LineJoinRound);
        g.DrawPath(&pen, &path);
    }
    void dot(Color color, float x, float y, float rx, float ry = 0) {
        GraphicsPath p;
        ellipse(p, x, y, rx, ry > 0 ? ry : rx);
        detail(p, color);
    }
    static void ellipse(GraphicsPath& p, float x, float y, float rx, float ry) { p.AddEllipse(x - rx, y - ry, rx * 2, ry * 2); }

    template <class Draw>
    void at(float x, float y, float size, float degrees, Draw draw) {
        const auto state = g.Save();
        const float before = scale;
        g.TranslateTransform(x, y);
        g.RotateTransform(degrees);
        g.ScaleTransform(size, size);
        scale *= size;
        draw();
        scale = before;
        g.Restore(state);
    }
    /// Inner details that must not spill out of `path`.
    template <class Draw>
    void inside(const GraphicsPath& path, Draw draw) {
        if (ring) return;
        const auto state = g.Save();
        g.SetClip(&path, Gdiplus::CombineModeIntersect);
        draw();
        g.Restore(state);
    }

private:
    static constexpr float ringWidth = 1.15f;
    float scale = 1.0f;
};

/// A closed outline with rounded corners.
inline void rounded(GraphicsPath& p, const std::vector<PointF>& points, float radius) {
    const size_t n = points.size();
    for (size_t i = 0; i < n; ++i) {
        const PointF a = points[(i + n - 1) % n], b = points[i], c = points[(i + 1) % n];
        const auto toward = [&](PointF to) {
            const float dx = to.X - b.X, dy = to.Y - b.Y, len = std::max(0.01f, std::sqrt(dx * dx + dy * dy));
            const float t = std::min(0.5f, radius / len);
            return PointF(b.X + dx * t, b.Y + dy * t);
        };
        const PointF from = toward(a), to = toward(c);
        const auto pull = [&](PointF q) { return PointF(q.X + (b.X - q.X) * 0.62f, q.Y + (b.Y - q.Y) * 0.62f); };
        p.AddBezier(from, pull(from), pull(to), to);
    }
    p.CloseFigure();
}

enum class Mood { Awake, Cross };

/// The cat's face, about 20 units wide, centred on the origin.
inline void head(Painter& p, CatCoatTheme theme, Mood mood = Mood::Awake) {
    const Coat& c = p.coat;
    for (float side : {-1.0f, 1.0f}) {
        GraphicsPath ear;
        if (c.dopey) rounded(ear, {{side * 1.8f, -5.5f}, {side * 8.6f, -13.2f}, {side * 9.6f, -1.5f}}, 1.6f);
        else rounded(ear, {{side * 2.0f, -6.0f}, {side * 7.8f, -13.4f}, {side * 9.4f, -1.5f}}, 1.3f);
        p.shape(ear, c.ear);
        GraphicsPath inner;
        rounded(inner, {{side * 5.0f, -6.6f}, {side * 7.5f, -10.6f}, {side * 8.3f, -4.8f}}, 0.6f);
        const bool dark = c.ear == 0x161618 || c.ear == 0x2D211B;
        p.detail(inner, Painter::rgb(c.dopey ? 0xA9BAEE : (dark ? 0x4B3F45 : 0xE9A7A4)));
    }
    GraphicsPath face;
    if (c.dopey) {
        face.AddBezier(-10.4f, 4.0f, -9.6f, -11.0f, 9.6f, -11.0f, 10.4f, 4.0f);
        face.AddBezier(10.4f, 4.0f, 10.2f, 10.6f, -10.2f, 10.6f, -10.4f, 4.0f);
        face.CloseFigure();
    } else Painter::ellipse(face, 0, 0.6f, 10.0f, 8.4f);
    p.shape(face, c.fur);

    if (c.dopey) {
        p.dot(Painter::rgb(0xF8EDCB), 0, 2.6f, 7.2f, 5.6f);
        p.dot(Painter::rgb(0xCBAE8B), 0, 4.0f, 3.4f, 2.6f);
        for (float side : {-1.0f, 1.0f}) {
            if (mood == Mood::Cross) {
                GraphicsPath lid;
                lid.AddLine(side * 1.8f, 2.4f, side * 5.2f, 0.8f);
                p.line(lid, Painter::rgb(0x2C2F2A), 1.3f);
                continue;
            }
            p.dot(Painter::rgb(0x2C2F2A), side * 3.4f, 1.8f, 2.3f);
            p.dot(Painter::rgb(0xFFFBEA), side * 3.4f - 1.0f, 1.9f, 0.8f, 1.2f);
        }
        GraphicsPath mouth;
        mouth.AddArc(-2.2f, 4.0f, 2.2f, 2.0f, 180.0f, -180.0f);
        mouth.AddArc(0.0f, 4.0f, 2.2f, 2.0f, 180.0f, -180.0f);
        p.line(mouth, Painter::rgb(0x2C2F2A), 0.9f);
        return;
    }

    p.inside(face, [&] {
        const auto stripe = [&](float x1, float y1, float x2, float y2, float width) {
            GraphicsPath s;
            s.AddLine(x1, y1, x2, y2);
            p.line(s, Painter::rgb(c.mark), width);
        };
        GraphicsPath white;
        switch (theme) {
            case CatCoatTheme::Siamese:
                p.dot(Painter::rgb(0x6B5040), 0, 4.2f, 4.6f, 3.9f); // the dark muzzle
                break;
            case CatCoatTheme::Shorthair:
            case CatCoatTheme::OrangeWhite:
                stripe(-3.1f, -8.4f, -2.9f, -5.2f, 1.5f);
                stripe(3.1f, -8.4f, 2.9f, -5.2f, 1.5f);
                if (theme == CatCoatTheme::Shorthair) stripe(0, -8.4f, 0, -5.0f, 1.5f);
                stripe(-10.2f, 2.4f, -7.8f, 2.8f, 1.3f);
                stripe(10.2f, 2.4f, 7.8f, 2.8f, 1.3f);
                white.AddBezier(0.0f, theme == CatCoatTheme::Shorthair ? -3.6f : -8.0f, 1.2f, -1.0f, 6.6f, 3.0f, 7.4f, 9.4f);
                white.AddLine(7.4f, 9.4f, -7.4f, 9.4f);
                white.AddBezier(-7.4f, 9.4f, -6.6f, 3.0f, -1.2f, -1.0f, 0.0f, theme == CatCoatTheme::Shorthair ? -3.6f : -8.0f);
                white.CloseFigure();
                p.detail(white, Painter::rgb(0xF6F1E6));
                break;
            case CatCoatTheme::OrcaCat:
                white.AddBezier(-7.6f, 9.8f, -6.8f, 5.2f, -4.2f, 5.6f, 0.0f, 6.0f);
                white.AddBezier(0.0f, 6.0f, 4.2f, 5.6f, 6.8f, 5.2f, 7.6f, 9.8f);
                white.CloseFigure();
                p.detail(white, Painter::rgb(0xF3F2EE));
                break;
            default: break;
        }
    });
    for (float side : {-1.0f, 1.0f}) {
        if (mood == Mood::Cross) {
            GraphicsPath lid;
            lid.AddLine(side * 2.2f, 1.6f, side * 6.4f, -0.8f);
            p.line(lid, p.eye, 1.6f);
            continue;
        }
        p.dot(p.eye, side * 4.4f, 0.0f, 2.9f, 2.7f);
        p.dot(Painter::rgb(0x121214), side * 4.4f, 0.0f, 0.95f, 2.0f);
        p.dot(Painter::rgb(0xFFFFFF), side * 4.4f - 0.9f, -1.0f, 0.6f);
    }
    GraphicsPath nose;
    rounded(nose, {{-1.3f, 3.0f}, {1.3f, 3.0f}, {0, 4.6f}}, 0.4f);
    const bool darkNose = theme == CatCoatTheme::Siamese;
    p.detail(nose, Painter::rgb(darkNose ? 0x1E1512 : 0xE58F92));
}

/// Four toe beans and a pad, about 10 units wide.
inline void pads(Painter& p, unsigned hex) {
    const Color pink = Painter::rgb(hex);
    GraphicsPath pad;
    rounded(pad, {{0, -0.8f}, {4.0f, 2.6f}, {2.6f, 5.0f}, {0, 4.2f}, {-2.6f, 5.0f}, {-4.0f, 2.6f}}, 2.0f);
    p.detail(pad, pink);
    p.dot(pink, -4.6f, -1.2f, 1.25f, 1.6f);
    p.dot(pink, -1.7f, -3.5f, 1.3f, 1.7f);
    p.dot(pink, 1.7f, -3.5f, 1.3f, 1.7f);
    p.dot(pink, 4.6f, -1.2f, 1.25f, 1.6f);
}

constexpr unsigned BeanPink = 0xEE9FA6;

/// The coat's own touch on a flat shape such as the arrow.
inline void pattern(Painter& p, CatCoatTheme theme, const GraphicsPath& path) {
    p.inside(path, [&] {
        const auto band = [&](unsigned hex, float from, float to) { // across the arrow's own direction
            GraphicsPath b;
            const PointF q[] = {{from, 0}, {0, from}, {0, to}, {to, 0}};
            b.AddPolygon(q, 4);
            p.detail(b, Painter::rgb(hex));
        };
        switch (theme) {
            case CatCoatTheme::Siamese: band(p.coat.mark, 0, 11.0f); break;
            case CatCoatTheme::Shorthair: for (float x : {11.0f, 16.0f, 21.0f}) band(p.coat.mark, x, x + 2.1f); break;
            case CatCoatTheme::OrangeWhite: band(0xF6F1E6, 0, 9.5f); for (float x : {13.0f, 18.0f}) band(p.coat.mark, x, x + 2.1f); break;
            case CatCoatTheme::OrcaCat: band(p.coat.mark, 0, 10.5f); break;
            case CatCoatTheme::DopeyCat: band(p.coat.paw, 0, 9.5f); break;
            default: break;
        }
    });
}

inline void arrow(Painter& p, CatCoatTheme theme) {
    GraphicsPath a;
    rounded(a, {{2.0f, 2.0f}, {2.0f, 20.6f}, {7.0f, 16.2f}, {15.2f, 15.2f}}, 1.3f);
    p.shape(a, p.coat.fur);
    // A black tip needs no pattern; white tips keep a dark line so the point never fades out.
    pattern(p, theme, a);
    if (theme == CatCoatTheme::OrcaCat) {
        GraphicsPath edge;
        rounded(edge, {{2.0f, 2.0f}, {2.0f, 20.6f}, {7.0f, 16.2f}, {15.2f, 15.2f}}, 1.3f);
        p.line(edge, Painter::rgb(p.coat.fur), 1.1f);
    }
}

/// Sitting with its back to you and the tail swinging: about 20 wide, 26 high, centred on (0, 0).
inline void sittingCat(Painter& p, CatCoatTheme theme, float phase) {
    const Coat& c = p.coat;
    const float swing = std::sin(phase * 6.2831853f), lag = std::sin(phase * 6.2831853f - 0.9f);
    GraphicsPath body, face;
    body.AddBezier(-4.4f, -3.0f, -9.4f, 2.0f, -10.0f, 11.6f, -5.6f, 11.8f);
    body.AddLine(-5.6f, 11.8f, 5.6f, 11.8f);
    body.AddBezier(5.6f, 11.8f, 10.0f, 11.6f, 9.4f, 2.0f, 4.4f, -3.0f);
    body.CloseFigure();
    const unsigned coatBody = theme == CatCoatTheme::DopeyCat ? c.mark : c.fur;
    p.shape(body, coatBody);
    if (c.paw != c.fur && !c.dopey) for (float side : {-1.0f, 1.0f}) { // hind feet
        GraphicsPath foot;
        Painter::ellipse(foot, side * 6.4f, 11.0f, 2.8f, 1.6f);
        p.pawRim(foot);
        p.shape(foot, c.paw);
    }
    for (float side : {-1.0f, 1.0f}) {
        GraphicsPath ear;
        rounded(ear, {{side * 1.4f, -9.6f}, {side * 5.6f, -14.4f}, {side * 6.8f, -5.6f}}, 1.1f);
        p.shape(ear, c.ear);
    }
    Painter::ellipse(face, 0, -5.2f, 7.4f, 5.9f);
    p.shape(face, c.fur);
    p.inside(body, [&] {
        if (theme != CatCoatTheme::Shorthair && theme != CatCoatTheme::OrangeWhite) return;
        for (float y : {3.0f, 6.4f}) for (float side : {-1.0f, 1.0f}) {
            GraphicsPath s;
            s.AddBezier(side * 9.6f, y + 0.6f, side * 7.6f, y, side * 6.4f, y, side * 4.8f, y + 1.0f);
            p.line(s, Painter::rgb(c.mark), 1.3f);
        }
    });
    p.inside(face, [&] {
        if (theme != CatCoatTheme::Shorthair && theme != CatCoatTheme::OrangeWhite) return;
        for (float x : {-2.6f, 0.0f, 2.6f}) {
            GraphicsPath s;
            s.AddLine(x, -10.6f, x, -7.4f);
            p.line(s, Painter::rgb(c.mark), 1.2f);
        }
    });
    // The tail lies over the back so its swing also shows on a black cat.
    GraphicsPath tail;
    const PointF base(0, 10.4f), mid(swing * 6.0f, 9.6f), bend(swing * 11.0f + lag * 2.0f, 6.0f), end(lag * 12.4f, 0.6f);
    tail.AddBezier(base, mid, bend, end);
    if (!p.ring) { // its own thin outline, where it crosses the body
        Gdiplus::Pen rim(Painter::rgb(theme == CatCoatTheme::ClassicBlack || theme == CatCoatTheme::OrcaCat ? 0x8E9490 : c.edge), 4.6f);
        rim.SetStartCap(Gdiplus::LineCapRound);
        rim.SetEndCap(Gdiplus::LineCapRound);
        const auto state = p.g.Save();
        p.g.SetClip(&body, Gdiplus::CombineModeIntersect);
        p.g.DrawPath(&rim, &tail);
        p.g.Restore(state);
    }
    const unsigned tailFur = theme == CatCoatTheme::Siamese ? c.mark : (c.dopey ? c.ear : c.fur);
    p.stroke(tail, tailFur, 3.2f);
}

/// 呆猫 curls into an egg and rolls, as it does when dragged.
inline void rollingEgg(Painter& p, float phase) {
    p.at(0, 0, 1, phase * 360.0f, [&] {
        GraphicsPath egg;
        Painter::ellipse(egg, 0, 0, 11.6f, 11.6f);
        p.shape(egg, p.coat.fur);
        p.inside(egg, [&] {
            p.dot(Painter::rgb(0x8FA3E2), -4.0f, -5.0f, 7.0f, 5.4f);
            p.dot(Painter::rgb(p.coat.fur), -2.0f, -1.6f, 8.6f, 6.6f);
        });
        p.dot(Painter::rgb(0xF8EDCB), 0, 1.6f, 7.4f, 6.0f);
        p.dot(Painter::rgb(0xCBAE8B), 0, 3.0f, 3.4f, 2.6f);
        for (float side : {-1.0f, 1.0f}) {
            p.dot(Painter::rgb(0x2C2F2A), side * 3.4f, 0.8f, 2.3f);
            p.dot(Painter::rgb(0xFFFBEA), side * 3.4f - 1.0f, 0.9f, 0.8f, 1.2f);
        }
        GraphicsPath mouth;
        mouth.AddArc(-2.2f, 3.0f, 2.2f, 2.0f, 180.0f, -180.0f);
        mouth.AddArc(0.0f, 3.0f, 2.2f, 2.0f, 180.0f, -180.0f);
        p.line(mouth, Painter::rgb(0x2C2F2A), 0.9f);
    });
}

inline void busyCat(Painter& p, CatCoatTheme theme, float phase) {
    if (theme == CatCoatTheme::DopeyCat) rollingEgg(p, phase);
    else sittingCat(p, theme, phase);
}

/// A double arrow with a paw in the middle, drawn upright and turned by the caller.
inline void doubleArrow(Painter& p) {
    GraphicsPath a;
    rounded(a, {{0, -14.0f}, {6.4f, -7.4f}, {2.0f, -7.4f}, {2.0f, 7.4f}, {6.4f, 7.4f}, {0, 14.0f},
                {-6.4f, 7.4f}, {-2.0f, 7.4f}, {-2.0f, -7.4f}, {-6.4f, -7.4f}}, 0.9f);
    p.shape(a, p.coat.fur);
}

inline void pawBadge(Painter& p, float size) {
    p.at(16, 16, size, 0, [&] {
        GraphicsPath disc;
        Painter::ellipse(disc, 0, 0, 7.2f, 7.0f);
        p.pawRim(disc);
        p.shape(disc, p.coat.paw);
        const bool samePaw = p.coat.paw == p.coat.fur; // the black cat: a thin rim sets the paw off
        if (samePaw) p.line(disc, Painter::rgb(0x8E9490), 0.8f);
        p.at(0, 0.2f, 1.0f, 0, [&] { pads(p, BeanPink); });
    });
}

inline void drawParts(Painter& p, Shape shape, CatCoatTheme theme, float phase) {
    const Coat& c = p.coat;
    switch (shape) {
        case Shape::Arrow:
            p.at(21.0f, 22.6f, 0.80f, 8, [&] { head(p, theme); });
            arrow(p, theme);
            break;
        case Shape::Help: {
            p.at(21.0f, 22.6f, 0.80f, 14, [&] { head(p, theme); });
            arrow(p, theme);
            GraphicsPath hook, point;
            hook.AddBezier(20.4f, 4.8f, 20.8f, 1.6f, 27.6f, 1.6f, 26.8f, 5.2f);
            hook.AddBezier(26.8f, 5.2f, 26.4f, 6.6f, 23.8f, 6.4f, 23.8f, 8.4f);
            p.stroke(hook, c.dopey ? c.fur : (c.edge == 0xFFFFFF ? c.fur : 0xFFFFFF), 1.9f);
            Painter::ellipse(point, 23.8f, 11.6f, 1.15f, 1.15f);
            p.shape(point, c.dopey ? c.fur : (c.edge == 0xFFFFFF ? c.fur : 0xFFFFFF));
            break;
        }
        case Shape::AppStarting:
            p.at(21.4f, 21.6f, 0.66f, 0, [&] { busyCat(p, theme, phase); });
            arrow(p, theme);
            break;
        case Shape::Wait:
            p.at(16, theme == CatCoatTheme::DopeyCat ? 16.0f : 16.9f, 1.04f, 0, [&] { busyCat(p, theme, phase); });
            break;
        case Shape::Cross: {
            for (int i = 0; i < 4; ++i) p.at(16, 16, 1, i * 90.0f, [&] {
                GraphicsPath arm;
                arm.AddLine(0.0f, -13.6f, 0.0f, -4.2f);
                p.stroke(arm, c.fur, 1.3f);
            });
            GraphicsPath centre;
            Painter::ellipse(centre, 16, 16, 0.8f, 0.8f);
            p.shape(centre, c.fur);
            p.at(25.4f, 25.6f, 0.62f, -18, [&] {
                GraphicsPath disc;
                Painter::ellipse(disc, 0, 0, 7.2f, 7.0f);
                p.pawRim(disc);
                p.shape(disc, c.paw);
                pads(p, BeanPink);
            });
            break;
        }
        case Shape::IBeam: {
            // The top bar is a pair of ears, the bottom one a pair of toes.
            GraphicsPath stem;
            stem.AddLine(16.0f, 8.0f, 16.0f, 27.0f);
            p.stroke(stem, c.fur, 1.7f);
            for (float side : {-1.0f, 1.0f}) {
                GraphicsPath ear, toe;
                rounded(ear, {{16.0f + side * 0.4f, 8.8f}, {16.0f + side * 4.2f, 2.4f}, {16.0f + side * 6.2f, 8.8f}}, 0.8f);
                p.shape(ear, c.ear);
                Painter::ellipse(toe, 16.0f + side * 2.6f, 27.6f, 2.7f, 1.7f);
                p.pawRim(toe);
                p.shape(toe, c.paw);
            }
            break;
        }
        case Shape::No: {
            p.at(16, 17.4f, 0.98f, 0, [&] { head(p, theme, Mood::Cross); });
            GraphicsPath sign;
            Painter::ellipse(sign, 16, 16, 12.6f, 12.6f);
            sign.StartFigure();
            sign.AddLine(7.1f, 7.1f, 24.9f, 24.9f);
            // Always a white rim: red on black fur is hard to see.
            if (!p.ring) {
                Gdiplus::Pen rim(Painter::rgb(0xFFFFFF), 4.4f), red(Painter::rgb(0xD8433B), 2.9f);
                p.g.DrawPath(&rim, &sign);
                p.g.DrawPath(&red, &sign);
            }
            break;
        }
        case Shape::SizeNS: case Shape::SizeWE: case Shape::SizeNWSE: case Shape::SizeNESW: {
            const float turn = shape == Shape::SizeNS ? 0.0f : (shape == Shape::SizeWE ? 90.0f : (shape == Shape::SizeNWSE ? -45.0f : 45.0f));
            p.at(16, 16, 1, turn, [&] { doubleArrow(p); });
            pawBadge(p, 0.70f);
            break;
        }
        case Shape::SizeAll:
            for (float turn : {0.0f, 90.0f}) p.at(16, 16, 1, turn, [&] { doubleArrow(p); });
            pawBadge(p, 0.80f);
            break;
        case Shape::Up: {
            GraphicsPath a;
            rounded(a, {{16, 2}, {23.4f, 11.4f}, {18.6f, 11.4f}, {18.6f, 18}, {13.4f, 18}, {13.4f, 11.4f}, {8.6f, 11.4f}}, 1.1f);
            p.at(16, 23.4f, 0.78f, 0, [&] { head(p, theme); });
            p.shape(a, c.fur);
            break;
        }
        case Shape::Hand: {
            // A raised paw. The two middle toes reach the click point.
            GraphicsPath arm, paw;
            // The Siamese has dark legs, which need a light ring instead of the brown one.
            const bool darkLeg = theme == CatCoatTheme::Siamese;
            if (darkLeg) p.edge = c.fur;
            arm.AddBezier(6.0f, 13.0f, 7.0f, 22.0f, 11.0f, 26.0f, 14.6f, 30.2f);
            arm.AddLine(14.6f, 30.2f, 25.0f, 30.2f);
            arm.AddBezier(25.0f, 30.2f, 23.6f, 24.0f, 21.0f, 20.0f, 20.0f, 13.0f);
            arm.CloseFigure();
            p.shape(arm, darkLeg ? c.mark : c.fur);
            for (const auto& at : {PointF(4.9f, 10.2f), PointF(10.2f, 5.8f), PointF(16.0f, 6.0f), PointF(20.8f, 10.6f)})
                Painter::ellipse(paw, at.X, at.Y, 3.2f, 3.9f);
            Painter::ellipse(paw, 12.9f, 13.8f, 8.6f, 7.6f);
            paw.SetFillMode(Gdiplus::FillModeWinding);
            p.pawRim(paw);
            p.shape(paw, c.paw);
            p.at(12.9f, 11.6f, 1.36f, 0, [&] { pads(p, BeanPink); });
            break;
        }
    }
}

/// Draws one frame, `size` pixels square, as premultiplied BGRA rows from the top.
inline std::vector<DWORD> render(Shape shape, CatCoatTheme theme, EyeColorTheme eyes, int size, int frame = 0) {
    using namespace Gdiplus;
    const int over = size <= 64 ? 4 : 2, big = size * over; // drawn larger and averaged down for clean edges
    std::vector<DWORD> large((size_t)big * big), out((size_t)size * size);
    {
        Bitmap bitmap(big, big, big * 4, PixelFormat32bppPARGB, (BYTE*)large.data());
        Graphics g(&bitmap);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        g.ScaleTransform(big / Grid, big / Grid);
        Painter p(g, coatFor(theme), CatRenderer::eyePrimary(eyes));
        const float phase = (float)frame / frameCount(shape);
        for (bool ring : {true, false}) {
            p.ring = ring;
            drawParts(p, shape, theme, phase);
        }
    }
    for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x) {
        unsigned sum[4] = {};
        for (int j = 0; j < over; ++j) for (int i = 0; i < over; ++i) {
            const DWORD v = large[(size_t)(y * over + j) * big + x * over + i];
            for (int k = 0; k < 4; ++k) sum[k] += (v >> (k * 8)) & 255;
        }
        DWORD v = 0;
        for (int k = 0; k < 4; ++k) v |= ((sum[k] + over * over / 2) / (over * over)) << (k * 8);
        out[(size_t)y * size + x] = v;
    }
    return out;
}

} // namespace cursorart
