#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include "Season.hpp"

/// Colours and shared shapes of the icon bar, tooltips, key bubbles and right-click menu.
/// Keep in step with Sources/UiTheme.swift.
namespace ui {

using Gdiplus::Color;

inline Color rgb(unsigned hex, BYTE a = 255) { return Color(a, (hex >> 16) & 255, (hex >> 8) & 255, hex & 255); }

inline Color mix(Color a, Color b, float t) {
    auto lerp = [t](BYTE x, BYTE y) { return (BYTE)(x + (y - x) * t + 0.5f); };
    return Color(lerp(a.GetA(), b.GetA()), lerp(a.GetR(), b.GetR()), lerp(a.GetG(), b.GetG()), lerp(a.GetB(), b.GetB()));
}

struct Theme {
    bool christmas;
    Color panel;      // menu and icon bar background
    Color panelEdge;  // thin lower edge of the icon bar
    Color raised;     // track behind segmented buttons
    Color line;       // separators
    Color hover;      // hovered menu row
    Color text, subtext;
    Color accent;     // "on" eyes, today's count, selection rings
    Color lit;        // "on" bar drawn on a keycap
    Color cap, capEdge, capInk;
    Color tip, tipText;
};

inline const Theme& everyday() {
    static const Theme t = {false, rgb(0x18181B), rgb(0x0C0C0E), rgb(0x242428), rgb(0x313136), rgb(0x2A2A2F),
                            rgb(0xF4F2EA), rgb(0xA6A59E), rgb(0xC8F440), rgb(0x6E8F00),
                            rgb(0xF7F6F0), rgb(0xBDBAB0), rgb(0x1F1F24), rgb(0x18181B), rgb(0xF4F2EA)};
    return t;
}

inline const Theme& christmas() {
    static const Theme t = {true, rgb(0x14352B), rgb(0x0C241D), rgb(0x1D4538), rgb(0x2A5546), rgb(0x1F4A3C),
                            rgb(0xFBF4E6), rgb(0xA9C2B5), rgb(0xF2C14E), rgb(0xC2392F),
                            rgb(0xFBF4E6), rgb(0xC9BCA2), rgb(0x14352B), rgb(0xB8322A), rgb(0xFFF6E8)};
    return t;
}

/// The interface dresses up together with the cat, so the holiday switch covers both.
inline const Theme& themeFor(season::Outfit outfit) {
    return outfit == season::Outfit::SantaHat ? christmas() : everyday();
}

inline void roundRect(Gdiplus::GraphicsPath& p, float x, float y, float w, float h, float r) {
    float d = std::min(r * 2.0f, std::min(w, h));
    p.AddArc(x, y, d, d, 180.0f, 90.0f);
    p.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    p.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    p.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    p.CloseFigure();
}

inline void fillRound(Gdiplus::Graphics& g, Color c, float x, float y, float w, float h, float r) {
    if (w <= 0.0f || h <= 0.0f) return;
    Gdiplus::GraphicsPath p;
    roundRect(p, x, y, w, h, r);
    Gdiplus::SolidBrush b(c);
    g.FillPath(&b, &p);
}

/// Interface text the way Windows draws its own menus: ClearType, with every stroke on whole pixels.
/// GDI+ text looks soft here because the shapes need a half-pixel offset, which spreads each stroke of
/// the letters over two pixels. Sizes are in the units of the Graphics; `back` is the solid colour behind the text.
class Text {
public:
    Text(Gdiplus::Graphics& g, float size, bool bold = false) : g(g) {
        Gdiplus::Matrix transform;
        g.GetTransform(&transform);
        transform.GetElements(m);
        scale = m[0] > 0.0f ? m[0] : 1.0f;
        dc = CreateCompatibleDC(nullptr);
        old = SelectObject(dc, font(std::max(1, (int)std::lround(size * scale)), bold));
    }
    ~Text() {
        SelectObject(dc, old);
        DeleteDC(dc);
    }
    Text(const Text&) = delete;
    Text& operator=(const Text&) = delete;

    Gdiplus::SizeF measure(const std::wstring& s) const {
        SIZE size = {};
        GetTextExtentPoint32W(dc, s.c_str(), (int)s.size(), &size);
        return {size.cx / scale, size.cy / scale};
    }

    /// Centred vertically in `box`. One line, cut off with an ellipsis, unless `wrap` is set.
    void draw(const std::wstring& s, Color ink, Color back, const Gdiplus::RectF& box,
              Gdiplus::StringAlignment align = Gdiplus::StringAlignmentNear, bool wrap = false) const {
        if (s.empty()) return;
        const float left = m[4] + box.X * scale, top = m[5] + box.Y * scale, width = box.Width * scale, height = box.Height * scale;
        const UINT flags = DT_NOPREFIX | (wrap ? DT_WORDBREAK : DT_SINGLELINE | DT_END_ELLIPSIS);
        RECT needed = {0, 0, (LONG)std::ceil(width), 0};
        const int count = (int)s.size();
        DrawTextW(dc, s.c_str(), count, &needed, flags | DT_CALCRECT);
        const LONG w = std::min(needed.right, (LONG)std::ceil(width)), h = needed.bottom;
        if (w <= 0 || h <= 0) return;
        const float spare = width - w;
        const int x = (int)std::lround(left + (align == Gdiplus::StringAlignmentFar ? spare : align == Gdiplus::StringAlignmentCenter ? spare * 0.5f : 0.0f));
        // The font keeps more room above its letters than below, so the middle of the line sits a little low.
        const int y = (int)std::lround(top + (height - h) * 0.5f - h * 0.045f);

        const LONG pad = 2; // ClearType reaches slightly past the letters
        BITMAPINFO info = {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = w + pad * 2;
        info.bmiHeader.biHeight = -h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        void* bits = nullptr;
        HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bitmap || !bits) return;
        HGDIOBJ before = SelectObject(dc, bitmap);
        RECT area = {0, 0, w + pad * 2, h}, line = {pad, 0, pad + w, h};
        SetBkColor(dc, back.ToCOLORREF());
        ExtTextOutW(dc, 0, 0, ETO_OPAQUE, &area, nullptr, 0, nullptr); // fills the area with the background
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, ink.ToCOLORREF());
        DrawTextW(dc, s.c_str(), count, &line, flags);
        GdiFlush();
        for (LONG i = 0; i < area.right * h; ++i) ((BYTE*)bits)[i * 4 + 3] = 255; // GDI leaves the alpha at zero
        {
            Gdiplus::Bitmap image(area.right, h, area.right * 4, PixelFormat32bppPARGB, (BYTE*)bits);
            const auto state = g.Save();
            g.ResetTransform();
            g.SetInterpolationMode(Gdiplus::InterpolationModeNearestNeighbor);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
            g.DrawImage(&image, Gdiplus::Rect(x - pad, y, area.right, h), 0, 0, area.right, h, Gdiplus::UnitPixel);
            g.Restore(state);
        }
        SelectObject(dc, before);
        DeleteObject(bitmap);
    }

private:
    Gdiplus::Graphics& g;
    Gdiplus::REAL m[6] = {};
    float scale = 1.0f;
    HDC dc;
    HGDIOBJ old;

    /// Kept for the life of the app; the interface only uses a handful of sizes.
    static HFONT font(int pixels, bool bold) {
        static std::map<std::pair<int, bool>, HFONT> fonts;
        HFONT& f = fonts[{pixels, bold}];
        if (!f) f = CreateFontW(-pixels, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
        return f;
    }
};

/// Snow lying along a top edge: smooth above, uneven drips below. `size` 1 suits the menu.
inline void drawSnow(Gdiplus::Graphics& g, float x, float y, float w, float size, BYTE alpha = 255) {
    static const float widths[] = {22, 17, 26, 19, 24, 16, 28}, drips[] = {8, 6, 11, 5, 9, 6, 10};
    const float r = std::min(9.0f * size, w * 0.5f), base = y + 10.0f * size;
    Gdiplus::GraphicsPath p;
    p.AddArc(x, y, r * 2, r * 2, 180.0f, 90.0f);
    p.AddArc(x + w - r * 2, y, r * 2, r * 2, 270.0f, 90.0f);
    float right = x + w, at = right;
    for (int i = 0; at > x + 0.1f; ++i) {
        float step = widths[i % 7] * size;
        if (at - step < x + 10.0f * size) step = at - x;
        const float next = at - step, drip = drips[i % 7] * size * 0.667f;
        p.AddBezier(at, base, at - step / 3, base + drip, next + step / 3, base + drip, next, base);
        at = next;
    }
    p.CloseFigure();
    Gdiplus::SolidBrush snow(rgb(0xFFFFFF, alpha));
    g.FillPath(&snow, &p);
}

/// A string of coloured lights hanging in `loops` swags below y.
inline void drawLights(Gdiplus::Graphics& g, float x, float y, float w, int loops) {
    static const unsigned bulbs[] = {0xE4574B, 0xF2C14E, 0x8CCB9B, 0xFBF4E6};
    const float loop = w / loops, sag = 8.0f;
    Gdiplus::Pen wire(rgb(0x6F9A86), 1.2f);
    Gdiplus::SolidBrush socket(rgb(0x6F9A86));
    int n = 0;
    for (int i = 0; i < loops; ++i) {
        const float left = x + loop * i;
        g.DrawBezier(&wire, left, y, left + loop / 3, y + sag * 4 / 3, left + loop * 2 / 3, y + sag * 4 / 3, left + loop, y);
        for (float t : {0.25f, 0.5f, 0.75f}) {
            const float bx = left + loop * t, by = y + sag * 4 * t * (1 - t);
            g.FillRectangle(&socket, bx - 1.3f, by - 0.5f, 2.6f, 3.0f);
            Gdiplus::SolidBrush bulb(rgb(bulbs[n++ % 4]));
            g.FillEllipse(&bulb, bx - 2.8f, by + 2.0f, 5.6f, 7.6f);
        }
    }
}

/// The menu's check mark: an open cat eye when on, a closed one when off. Centred on (x, y).
inline void drawEye(Gdiplus::Graphics& g, const Theme& t, float x, float y, bool open) {
    if (open) {
        Gdiplus::SolidBrush iris(t.accent), pupil(t.panel);
        g.FillEllipse(&iris, x - 10.0f, y - 7.8f, 20.0f, 15.6f);
        g.FillEllipse(&pupil, x - 2.5f, y - 6.0f, 5.0f, 12.0f);
    } else {
        Gdiplus::Pen lid(t.subtext, 2.0f);
        lid.SetStartCap(Gdiplus::LineCapRound);
        lid.SetEndCap(Gdiplus::LineCapRound);
        g.DrawBezier(&lid, x - 8.5f, y - 1.5f, x - 3.0f, y + 3.2f, x + 3.0f, y + 3.2f, x + 8.5f, y - 1.5f);
    }
}

struct Keycap { Color face, edge, ink; };

/// Key bubbles: milk white normally, red, green and cream caps at Christmas.
inline Keycap bubbleFor(const Theme& t, wchar_t first) {
    if (!t.christmas) return {t.cap, rgb(0x26262B), t.capInk};
    switch (first % 3) {
        case 0: return {rgb(0x2C7A5B), rgb(0x174A36), rgb(0xFFFFFF)};
        case 1: return {t.cap, t.capEdge, t.capInk};
        default: return {rgb(0xC2392F), rgb(0x7F211B), rgb(0xFFF6E8)};
    }
}

} // namespace ui
