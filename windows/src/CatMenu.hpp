#pragma once
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>
#include "CatRenderer.hpp"
#include "UiTheme.hpp"

/// The styled right-click menu. An ordinary HMENU stays the description of what is in the menu, so
/// features keep adding lines with AppendMenuW; anything without a kind is drawn as a plain row.
/// Keep the look and the grouping in step with Sources/CatMenu.swift.
namespace catmenu {

enum class Kind : ULONG_PTR {
    Row,      // plain line; an open eye shows when it is checked
    Toggle,   // on/off line that leaves the menu open; payload 1 closes it (the command restarts the app)
    Choice,   // one of several lines, leaves the menu open
    Caption,  // small heading; text after a tab is shown on the right
    Note,     // warning line, not clickable
    Stats,    // "count\trest"
    Tile,     // big keycap button, neighbours share one line
    Segment,  // one part of a segmented button, neighbours share one line
    Swatch,   // colour chip, payload is 0xRRGGBB
    Half      // two lines side by side
};
constexpr unsigned FocusIcon = 1000; // Tile payloads are a PetControl value or this

/// Appends an item with a look of its own. Text after a tab goes to the right-hand side.
inline void add(HMENU menu, Kind kind, UINT id, const std::wstring& text, UINT flags = 0, unsigned payload = 0) {
    AppendMenuW(menu, MF_STRING | flags, id, text.c_str());
    MENUITEMINFOW info = {sizeof(info)};
    info.fMask = MIIM_DATA;
    info.dwItemData = (ULONG_PTR)kind | ((ULONG_PTR)payload << 8);
    SetMenuItemInfoW(menu, GetMenuItemCount(menu) - 1, TRUE, &info);
}

struct Item {
    Kind kind = Kind::Row;
    bool separator = false, checked = false, enabled = true;
    unsigned payload = 0;
    UINT id = 0;
    HMENU sub = nullptr;
    std::wstring text, value;
    Gdiplus::RectF box; // in layout units, relative to the panel
    bool clickable() const {
        return !separator && enabled && kind != Kind::Caption && kind != Kind::Note && kind != Kind::Stats;
    }
    bool staysOpen() const {
        return (kind == Kind::Toggle && payload == 0) || kind == Kind::Choice || kind == Kind::Segment || kind == Kind::Swatch;
    }
};

struct Panel {
    static constexpr float Margin = 22.0f; // room for the shadow and the snow
    float width = 300.0f, height = 0.0f;
    bool main = true;
    std::vector<Item> items;

    static const Gdiplus::Font& font(float size, bool bold = false) {
        return CatRenderer::cachedFont(L"Microsoft YaHei UI", size, bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular);
    }

    void load(HMENU menu, bool isMain, const ui::Theme& theme) {
        main = isMain;
        width = isMain ? 300.0f : 286.0f;
        items.clear();
        const int count = GetMenuItemCount(menu);
        for (int i = 0; i < count; ++i) {
            wchar_t text[256] = {};
            MENUITEMINFOW info = {sizeof(info)};
            info.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_SUBMENU | MIIM_DATA | MIIM_STRING;
            info.dwTypeData = text;
            info.cch = 255;
            if (!GetMenuItemInfoW(menu, i, TRUE, &info)) continue;
            Item item;
            item.kind = (Kind)(info.dwItemData & 0xFF);
            item.payload = (unsigned)(info.dwItemData >> 8);
            item.separator = (info.fType & MFT_SEPARATOR) != 0;
            item.checked = (info.fState & MFS_CHECKED) != 0;
            item.enabled = (info.fState & MFS_DISABLED) == 0;
            item.id = info.wID;
            item.sub = info.hSubMenu;
            item.text = text;
            const size_t tab = item.text.find(L'\t');
            if (tab != std::wstring::npos) {
                item.value = item.text.substr(tab + 1);
                item.text.resize(tab);
            }
            // Two separators in a row, or one at either end, would leave an odd gap.
            if (item.separator && (items.empty() || items.back().separator || i == count - 1)) continue;
            items.push_back(item);
        }
        arrange(theme);
    }

    void arrange(const ui::Theme& theme) {
        float y = main && theme.christmas ? 40.0f : 12.0f;
        for (size_t i = 0; i < items.size();) {
            Item& item = items[i];
            if (item.separator) {
                item.box = {14.0f, y + 6.0f, width - 28.0f, 1.0f};
                y += 13.0f;
                ++i;
                continue;
            }
            size_t run = 1;
            const auto grouped = [&](size_t limit) {
                while (run < limit && i + run < items.size() && items[i + run].kind == item.kind && !items[i + run].separator) ++run;
            };
            switch (item.kind) {
                case Kind::Tile: {
                    grouped(4);
                    const float gap = 8.0f, w = (width - 28.0f - gap * (run - 1)) / run;
                    for (size_t k = 0; k < run; ++k) items[i + k].box = {14.0f + k * (w + gap), y, w, 68.0f};
                    y += 78.0f;
                    break;
                }
                case Kind::Segment: {
                    grouped(5);
                    const float w = (width - 34.0f) / run;
                    for (size_t k = 0; k < run; ++k) items[i + k].box = {17.0f + k * w, y + 3.0f, w, 30.0f};
                    y += 42.0f;
                    break;
                }
                case Kind::Swatch:
                    grouped(7);
                    for (size_t k = 0; k < run; ++k) items[i + k].box = {18.0f + k * 37.0f, y + 3.0f, 28.0f, 28.0f};
                    y += 40.0f;
                    break;
                case Kind::Half:
                    grouped(2);
                    for (size_t k = 0; k < run; ++k)
                        items[i + k].box = {6.0f + k * (width - 12.0f) / run, y, (width - 12.0f) / run, 36.0f};
                    y += 36.0f;
                    break;
                case Kind::Stats: item.box = {18.0f, y, width - 36.0f, 32.0f}; y += 42.0f; break;
                case Kind::Caption: item.box = {18.0f, y + 6.0f, width - 36.0f, 20.0f}; y += 28.0f; break;
                case Kind::Note: item.box = {14.0f, y, width - 28.0f, 40.0f}; y += 48.0f; break;
                default: item.box = {6.0f, y, width - 12.0f, 35.0f}; y += 35.0f; break;
            }
            i += run;
        }
        height = y + 10.0f;
    }

    int hit(float x, float y) const {
        for (size_t i = 0; i < items.size(); ++i)
            if (items[i].clickable() && items[i].box.Contains(x, y)) return (int)i;
        return -1;
    }

    void text(Gdiplus::Graphics& g, const std::wstring& s, const Gdiplus::Font& f, Gdiplus::Color c, Gdiplus::RectF box,
              Gdiplus::StringAlignment align = Gdiplus::StringAlignmentNear, bool wrap = false) const {
        Gdiplus::StringFormat format(Gdiplus::StringFormat::GenericTypographic());
        format.SetAlignment(align);
        format.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        format.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        if (!wrap) format.SetFormatFlags(format.GetFormatFlags() | Gdiplus::StringFormatFlagsNoWrap);
        Gdiplus::SolidBrush ink(c);
        g.DrawString(s.c_str(), -1, &f, box, &format, &ink);
    }

    float measure(Gdiplus::Graphics& g, const std::wstring& s, const Gdiplus::Font& f) const {
        Gdiplus::RectF out;
        g.MeasureString(s.c_str(), -1, &f, Gdiplus::PointF(0, 0), Gdiplus::StringFormat::GenericTypographic(), &out);
        return out.Width;
    }

    void draw(Gdiplus::Graphics& g, const ui::Theme& t, int hover, int pressed, int openSub) const {
        using namespace Gdiplus;
        for (int i = 14; i > 0; --i)
            ui::fillRound(g, ui::rgb(0x101414, 5), -(float)i, 6.0f - i, width + i * 2, height + i * 2, 16.0f + i);
        ui::fillRound(g, t.panel, 0, 0, width, height, 16.0f);
        // A hairline keeps the dark panel visible on a dark desktop.
        GraphicsPath edge;
        ui::roundRect(edge, 0.5f, 0.5f, width - 1.0f, height - 1.0f, 15.5f);
        Pen hairline(t.line, 1.0f);
        g.DrawPath(&hairline, &edge);
        if (main && t.christmas) {
            ui::drawLights(g, 6.0f, 9.0f, width - 12.0f, 4);
            ui::drawSnow(g, -2.0f, -8.0f, width + 4.0f, 1.0f);
        }

        for (size_t i = 0; i < items.size(); ++i) {
            const Item& item = items[i];
            const RectF& b = item.box;
            const bool hot = (int)i == hover && item.clickable();
            const Color ink = item.enabled ? t.text : ui::mix(t.panel, t.text, 0.42f);
            if (item.separator) {
                ui::fillRound(g, t.line, b.X, b.Y, b.Width, 1.0f, 0.5f);
                continue;
            }
            switch (item.kind) {
                case Kind::Stats: {
                    const Font& big = font(22.0f, true);
                    const float w = measure(g, item.text, big);
                    text(g, item.text, big, t.accent, {b.X, b.Y, w + 6.0f, b.Height});
                    text(g, L"今日击键", font(13.0f), t.text, {b.X + w + 7.0f, b.Y + 3.0f, 60.0f, b.Height});
                    text(g, item.value, font(12.0f), t.subtext, {b.X + w + 68.0f, b.Y + 3.0f, b.Width - w - 68.0f, b.Height}, StringAlignmentFar);
                    break;
                }
                case Kind::Caption:
                    text(g, item.text, font(12.0f), t.subtext, b);
                    text(g, item.value, font(12.0f), t.text, b, StringAlignmentFar);
                    break;
                case Kind::Note:
                    ui::fillRound(g, t.raised, b.X, b.Y, b.Width, b.Height, 10.0f);
                    text(g, item.text, font(12.0f), t.accent, {b.X + 12.0f, b.Y, b.Width - 24.0f, b.Height}, StringAlignmentNear, true);
                    break;
                case Kind::Tile: {
                    const bool down = hot && (int)i == pressed;
                    const float top = b.Y + (down ? 2.0f : 0.0f);
                    Color face = item.enabled ? t.cap : ui::mix(t.cap, t.panel, 0.5f);
                    if (hot) face = ui::mix(face, t.accent, 0.34f);
                    if (!down) ui::fillRound(g, item.enabled ? t.capEdge : ui::mix(t.capEdge, t.panel, 0.5f), b.X, top + 3.0f, b.Width, 44.0f, 11.0f);
                    ui::fillRound(g, face, b.X, top, b.Width, 44.0f, 11.0f);
                    if (item.checked) ui::fillRound(g, t.lit, b.X + b.Width * 0.5f - 10.0f, top + 37.5f, 20.0f, 3.0f, 1.5f);
                    auto state = g.Save();
                    g.TranslateTransform(b.X + b.Width * 0.5f, top + (item.checked ? 20.5f : 22.0f));
                    g.ScaleTransform(1.45f, 1.45f);
                    const Color iconInk = item.enabled ? t.capInk : ui::mix(t.capInk, face, 0.5f);
                    if (item.payload == FocusIcon) drawTimer(g, iconInk);
                    else CatRenderer::drawControlSymbol(g, (PetControl)item.payload, iconInk, DeskMode::Auto);
                    g.Restore(state);
                    text(g, item.text, font(12.0f), ink, {b.X - 4.0f, b.Y + 50.0f, b.Width + 8.0f, 18.0f}, StringAlignmentCenter);
                    break;
                }
                case Kind::Segment: {
                    if (i == 0 || items[i - 1].kind != Kind::Segment || items[i - 1].box.Y != b.Y)
                        ui::fillRound(g, t.raised, 14.0f, b.Y - 3.0f, width - 28.0f, b.Height + 6.0f, 11.0f);
                    if (item.checked) ui::fillRound(g, t.cap, b.X, b.Y, b.Width, b.Height, 8.0f);
                    else if (hot) ui::fillRound(g, t.line, b.X, b.Y, b.Width, b.Height, 8.0f);
                    text(g, item.text, font(13.0f), item.checked ? t.capInk : ink, b, StringAlignmentCenter);
                    break;
                }
                case Kind::Swatch: {
                    if (item.checked || hot)
                        ui::fillRound(g, item.checked ? t.accent : t.subtext, b.X - 4.0f, b.Y - 4.0f, b.Width + 8.0f, b.Height + 8.0f, 12.0f);
                    if (item.checked || hot) ui::fillRound(g, t.panel, b.X - 2.0f, b.Y - 2.0f, b.Width + 4.0f, b.Height + 4.0f, 10.0f);
                    else ui::fillRound(g, t.line, b.X - 1.0f, b.Y - 1.0f, b.Width + 2.0f, b.Height + 2.0f, 9.5f);
                    ui::fillRound(g, ui::rgb(item.payload), b.X, b.Y, b.Width, b.Height, 8.5f);
                    break;
                }
                default: {
                    if (hot || (int)i == openSub) ui::fillRound(g, t.hover, b.X, b.Y, b.Width, b.Height, 9.0f);
                    const bool right = item.kind == Kind::Half && b.X > 10.0f;
                    RectF inner(b.X + 12.0f, b.Y, b.Width - 24.0f, b.Height);
                    if (item.sub) {
                        Pen chevron(t.subtext, 1.6f);
                        chevron.SetStartCap(LineCapRound); chevron.SetEndCap(LineCapRound); chevron.SetLineJoin(LineJoinRound);
                        const float x = b.X + b.Width - 16.0f, y = b.Y + b.Height * 0.5f;
                        const PointF points[] = {{x - 2.0f, y - 4.2f}, {x + 2.2f, y}, {x - 2.0f, y + 4.2f}};
                        g.DrawLines(&chevron, points, 3);
                        inner.Width -= 14.0f;
                    } else if (item.checked || item.kind == Kind::Toggle) {
                        ui::drawEye(g, t, b.X + b.Width - 22.0f, b.Y + b.Height * 0.5f, item.checked);
                        inner.Width -= 28.0f;
                    }
                    if (!item.value.empty()) {
                        const float w = measure(g, item.value, font(12.0f)) + 4.0f;
                        text(g, item.value, font(12.0f), t.subtext, {inner.X + inner.Width - w, inner.Y, w, inner.Height}, StringAlignmentFar);
                        inner.Width -= w + 6.0f;
                    }
                    text(g, item.text, font(14.0f), right ? t.subtext : ink, inner, right ? StringAlignmentFar : StringAlignmentNear);
                    break;
                }
            }
        }
    }

    static void drawTimer(Gdiplus::Graphics& g, Gdiplus::Color color) {
        using namespace Gdiplus;
        Pen pen(color, 1.25f);
        pen.SetStartCap(LineCapRound);
        pen.SetEndCap(LineCapRound);
        g.DrawEllipse(&pen, -5.6f, -4.4f, 11.2f, 11.2f);
        g.DrawLine(&pen, 0.0f, -4.6f, 0.0f, -7.0f);
        g.DrawLine(&pen, -2.0f, -7.2f, 2.0f, -7.2f);
        g.DrawLine(&pen, 0.0f, 1.2f, 2.4f, -1.2f);
    }
};

/// Shows the menu and runs its own message loop, like TrackPopupMenu.
class Popup {
public:
    using Build = std::function<HMENU()>;
    using Command = std::function<void(UINT)>;
    using Look = std::function<const ui::Theme&()>; // asked again after every command: a switch may change it

    /// Lines that leave the menu open run `command` at once. Any other choice is returned, 0 for none.
    static UINT track(HWND owner, POINT at, Look look, Build build, Command command) {
        if (current) { // a second right-click moves the open menu instead of stacking another one
            current->reopenAt = at;
            current->reopen = true;
            current->done = true;
            return 0;
        }
        UINT chosen = 0;
        bool again = true;
        while (again) {
            Popup popup(owner, at, look, build, command);
            current = &popup;
            chosen = popup.loop();
            current = nullptr;
            again = popup.reopen;
            at = popup.reopenAt;
        }
        return chosen;
    }

private:
    struct Level {
        HWND hwnd = nullptr;
        Panel panel;
        POINT origin = {}; // screen position of the panel's own corner, without the shadow margin
        int hover = -1, pressed = -1;
    };

    static inline Popup* current = nullptr;
    static constexpr UINT_PTR Tick = 1;
    static constexpr const wchar_t* ClassName = L"SachiCatMenuClass";

    HWND owner;
    POINT anchor;
    Look look;
    Build build;
    Command command;
    HMENU menu = nullptr;
    Level levels[2];
    int openSub = -1, wantedSub = -1;
    ULONGLONG wantedSince = 0;
    float scale = 1.0f;
    RECT work = {};
    UINT result = 0;
    bool done = false, busy = false, reopen = false;
    POINT reopenAt = {};

    Popup(HWND owner, POINT at, Look look, Build build, Command command)
        : owner(owner), anchor(at), look(std::move(look)), build(std::move(build)), command(std::move(command)) {}

    ~Popup() {
        for (int i = 1; i >= 0; --i) {
            HWND hwnd = levels[i].hwnd;
            levels[i].hwnd = nullptr;
            if (hwnd && IsWindow(hwnd)) DestroyWindow(hwnd);
        }
        if (menu) DestroyMenu(menu);
    }

    UINT loop() {
        menu = build();
        MONITORINFO monitor = {sizeof(monitor)};
        GetMonitorInfoW(MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST), &monitor);
        work = monitor.rcWork;
        registerClass();
        levels[0].hwnd = create(owner, 0);
        if (!levels[0].hwnd) return 0;
        const float dpi = GetDpiForWindow(levels[0].hwnd) / 96.0f;
        levels[0].panel.load(menu, true, look());
        // Never taller than the screen, whatever the display scaling is.
        float tallest = levels[0].panel.height;
        for (const Item& item : levels[0].panel.items) {
            if (!item.sub) continue;
            Panel sub;
            sub.load(item.sub, false, look());
            tallest = std::max(tallest, sub.height);
        }
        scale = std::max(0.5f, std::min(dpi, (work.bottom - work.top) / (tallest + 24.0f)));
        placeMain();
        paint(0);
        ShowWindow(levels[0].hwnd, SW_SHOW);
        SetForegroundWindow(levels[0].hwnd);
        SetTimer(levels[0].hwnd, Tick, 30, nullptr);
        GetAsyncKeyState(VK_LBUTTON); // forget presses from before the menu opened
        GetAsyncKeyState(VK_RBUTTON);

        MSG msg = {};
        while (!done) {
            const BOOL got = GetMessageW(&msg, nullptr, 0, 0);
            if (got <= 0) {
                if (got == 0) PostQuitMessage((int)msg.wParam);
                return 0;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        return result;
    }

    static void registerClass() {
        static bool registered = false;
        if (registered) return;
        WNDCLASSEXW wc = {sizeof(wc)};
        wc.lpfnWndProc = proc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = ClassName;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        registered = RegisterClassExW(&wc) != 0;
    }

    /// Created on the target monitor so that GetDpiForWindow already answers for it.
    HWND create(HWND parent, int level) {
        HWND hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | (level ? WS_EX_NOACTIVATE : 0),
                                    ClassName, L"SachiCat 菜单", WS_POPUP, anchor.x, anchor.y, 1, 1,
                                    parent, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (hwnd) SetWindowLongPtrW(hwnd, GWLP_USERDATA, level);
        return hwnd;
    }

    LONG px(float units) const { return (LONG)std::lround(units * scale); }

    void placeMain() {
        Panel& p = levels[0].panel;
        const LONG w = px(p.width), h = px(p.height);
        LONG x = anchor.x, y = anchor.y;
        if (x + w > work.right) x = anchor.x - w;
        if (y + h > work.bottom) y = anchor.y - h;
        const LONG snow = look().christmas ? px(8.0f) : 0;
        levels[0].origin = {std::max(work.left, std::min(x, work.right - w)),
                            std::max(work.top + snow, std::min(y, work.bottom - h))};
    }

    void openSubmenu(int index) {
        if (index == openSub) return;
        closeSubmenu();
        wantedSub = index;
        if (index < 0) return;
        const Item& item = levels[0].panel.items[index];
        if (!item.sub) return;
        if (!levels[1].hwnd) levels[1].hwnd = create(levels[0].hwnd, 1);
        if (!levels[1].hwnd) return;
        openSub = index;
        levels[1].panel.load(item.sub, false, look());
        placeSub();
        paint(1);
        ShowWindow(levels[1].hwnd, SW_SHOWNOACTIVATE);
        paint(0);
    }

    void placeSub() {
        const Panel& p = levels[1].panel;
        const LONG w = px(p.width), h = px(p.height), gap = px(8.0f);
        LONG x = levels[0].origin.x + px(levels[0].panel.width) + gap;
        if (x + w > work.right) x = levels[0].origin.x - gap - w;
        const LONG y = levels[0].origin.y + px(levels[0].panel.items[openSub].box.Y - 12.0f);
        levels[1].origin = {std::max(work.left, x), std::max(work.top, std::min(y, work.bottom - h))};
    }

    void closeSubmenu() {
        if (openSub < 0) return;
        openSub = wantedSub = -1;
        levels[1].hover = levels[1].pressed = -1;
        ShowWindow(levels[1].hwnd, SW_HIDE);
        paint(0);
    }

    void paint(int level) {
        Level& l = levels[level];
        if (!l.hwnd) return;
        const LONG margin = px(Panel::Margin);
        SIZE size = {px(l.panel.width) + margin * 2, px(l.panel.height) + margin * 2};
        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = size.cx;
        bmi.bmiHeader.biHeight = -size.cy;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        HDC screen = GetDC(nullptr);
        HDC dc = CreateCompatibleDC(screen);
        void* bits = nullptr;
        HBITMAP bitmap = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (bitmap && bits) {
            HGDIOBJ old = SelectObject(dc, bitmap);
            {
                Gdiplus::Bitmap surface(size.cx, size.cy, size.cx * 4, PixelFormat32bppPARGB, (BYTE*)bits);
                Gdiplus::Graphics g(&surface);
                prepare(g, scale, (float)margin);
                l.panel.draw(g, look(), l.hover, l.pressed, level == 0 ? openSub : -1);
            }
            POINT source = {}, target = {l.origin.x - margin, l.origin.y - margin};
            BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            UpdateLayeredWindow(l.hwnd, screen, &target, &size, dc, &source, 0, &blend, ULW_ALPHA);
            SelectObject(dc, old);
        }
        if (bitmap) DeleteObject(bitmap);
        DeleteDC(dc);
        ReleaseDC(nullptr, screen);
    }

public:
    static void prepare(Gdiplus::Graphics& g, float scale, float margin) {
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit); // ClearType needs an opaque background
        g.TranslateTransform(margin, margin);
        g.ScaleTransform(scale, scale);
    }

private:
    int itemAt(int level, POINT screen) const {
        const Level& l = levels[level];
        return l.panel.hit((screen.x - l.origin.x) / scale, (screen.y - l.origin.y) / scale);
    }

    bool inside(int level, POINT screen) const {
        const Level& l = levels[level];
        if (level == 1 && openSub < 0) return false;
        return screen.x >= l.origin.x && screen.x < l.origin.x + px(l.panel.width) &&
               screen.y >= l.origin.y && screen.y < l.origin.y + px(l.panel.height);
    }

    void hoverAt(int level, POINT screen) {
        Level& l = levels[level];
        const int index = itemAt(level, screen);
        if (index != l.hover) {
            l.hover = index;
            paint(level);
        }
        if (level == 1) {
            wantedSub = openSub; // travelling into the submenu keeps it open
            return;
        }
        if (index != wantedSub) {
            wantedSub = index;
            wantedSince = GetTickCount64();
        }
    }

    void activate(int level, int index) {
        if (index < 0 || busy) return;
        const Item item = levels[level].panel.items[index];
        if (item.sub) {
            openSubmenu(index);
            return;
        }
        if (!item.staysOpen()) {
            result = item.id;
            done = true;
            return;
        }
        busy = true;
        command(item.id);
        busy = false;
        if (done || !IsWindow(levels[0].hwnd)) return;
        const std::wstring openText = openSub >= 0 ? levels[0].panel.items[openSub].text : L"";
        HMENU stale = menu;
        menu = build();
        levels[0].panel.load(menu, true, look());
        const LONG bottom = levels[0].origin.y + px(levels[0].panel.height);
        if (bottom > work.bottom) levels[0].origin.y -= bottom - work.bottom;
        if (openSub >= 0) {
            const auto& items = levels[0].panel.items;
            const auto same = std::find_if(items.begin(), items.end(), [&](const Item& i) { return i.sub && i.text == openText; });
            if (same != items.end()) {
                openSub = wantedSub = (int)(same - items.begin());
                levels[1].panel.load(same->sub, false, look());
                paint(1);
            } else {
                closeSubmenu();
            }
        }
        DestroyMenu(stale);
        for (Level& l : levels)
            if (l.hover >= (int)l.panel.items.size()) l.hover = -1;
        paint(0);
        // The command may have moved the cat back to the top of the window order.
        raise();
    }

    void raise() {
        for (int i = 0; i <= (openSub >= 0 ? 1 : 0); ++i)
            SetWindowPos(levels[i].hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }

    void key(WPARAM code) {
        const int level = openSub >= 0 && levels[1].hover >= 0 ? 1 : 0;
        Level& l = levels[level];
        const auto& items = l.panel.items;
        const auto step = [&](int from, int direction, bool sameLine) {
            const int count = (int)items.size();
            for (int n = 1; n <= count; ++n) {
                const int i = ((from + direction * n) % count + count) % count;
                if (!items[i].clickable()) continue;
                const bool same = from >= 0 && items[i].box.Y == items[from].box.Y;
                if (sameLine) return same ? i : from;
                if (!same) return i;
            }
            return from;
        };
        const int old = l.hover;
        const bool inGroup = old >= 0 && (step(old, 1, true) != old || step(old, -1, true) != old);
        switch (code) {
            case VK_DOWN: l.hover = step(old < 0 ? -1 : old, 1, false); break;
            case VK_UP: l.hover = step(old < 0 ? 0 : old, -1, false); break;
            case VK_RIGHT:
                if (inGroup) l.hover = step(old, 1, true);
                else if (level == 0 && old >= 0 && items[old].sub) enterSubmenu(old);
                break;
            case VK_LEFT:
                if (inGroup && step(old, -1, true) != old) l.hover = step(old, -1, true);
                else if (level == 1) closeSubmenu();
                break;
            case VK_RETURN:
            case VK_SPACE:
                if (old >= 0 && items[old].sub) enterSubmenu(old);
                else activate(level, old);
                return;
            case VK_ESCAPE:
                if (openSub >= 0) closeSubmenu();
                else done = true;
                return;
            default: return;
        }
        wantedSub = openSub;
        if (l.hover != old) paint(level);
    }

    void enterSubmenu(int index) {
        openSubmenu(index);
        if (openSub < 0) return;
        const auto& items = levels[1].panel.items;
        for (size_t i = 0; i < items.size(); ++i) {
            if (!items[i].clickable()) continue;
            levels[1].hover = (int)i;
            break;
        }
        paint(1);
    }

    void tick() {
        POINT cursor = {};
        GetCursorPos(&cursor);
        const bool clicked = ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8001) != 0;
        if (clicked && !inside(0, cursor) && !inside(1, cursor)) {
            done = true;
            return;
        }
        if (wantedSub != openSub && wantedSub >= 0 && GetTickCount64() - wantedSince > 160 && inside(0, cursor)) {
            if (levels[0].panel.items[wantedSub].sub) openSubmenu(wantedSub);
            else closeSubmenu();
        }
    }

    LRESULT handle(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        const int level = hwnd == levels[1].hwnd ? 1 : 0;
        switch (msg) {
            case WM_MOUSEACTIVATE:
                return MA_NOACTIVATE;
            case WM_ACTIVATE:
                if (level == 0 && LOWORD(wParam) == WA_INACTIVE && !busy) done = true;
                return 0;
            case WM_TIMER:
                if (wParam == Tick && !busy) tick();
                return 0;
            case WM_MOUSEMOVE: {
                POINT p = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                ClientToScreen(hwnd, &p);
                hoverAt(level, p);
                TRACKMOUSEEVENT leave = {sizeof(leave), TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&leave);
                return 0;
            }
            case WM_MOUSELEAVE:
                if (levels[level].hover >= 0) {
                    levels[level].hover = levels[level].pressed = -1;
                    paint(level);
                }
                return 0;
            case WM_LBUTTONDOWN:
                levels[level].pressed = levels[level].hover;
                paint(level);
                return 0;
            case WM_LBUTTONUP:
            case WM_RBUTTONUP: {
                POINT p = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                ClientToScreen(hwnd, &p);
                levels[level].pressed = -1;
                paint(level);
                activate(level, itemAt(level, p));
                return 0;
            }
            case WM_KEYDOWN:
                key(wParam);
                return 0;
            case WM_DESTROY:
                if (hwnd == levels[0].hwnd) {
                    levels[0].hwnd = nullptr;
                    done = true;
                } else if (hwnd == levels[1].hwnd) {
                    levels[1].hwnd = nullptr;
                }
                return 0;
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        if (current && (hwnd == current->levels[0].hwnd || hwnd == current->levels[1].hwnd))
            return current->handle(hwnd, msg, wParam, lParam);
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
};

} // namespace catmenu
