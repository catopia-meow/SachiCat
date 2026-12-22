#pragma once
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <functional>
#include "ReportCard.hpp"

#pragma comment(lib, "comdlg32.lib")

/// The window that shows the cards and saves or copies them as pictures.
/// Matches Sources/ReportWindow.swift.
class ReportWindow {
public:
    using Page = ReportCard::Page;

    /// `live` supplies the current counts, settings and cat each time the window repaints.
    struct Source {
        const progress::Tracker* tracker;
        const CatSettings* settings;
        const CatPhysics* cat;
    };

    void show(HINSTANCE instance, Source source, Page page) {
        source_ = source;
        page_ = page;
        back_ = 0;
        hoveredBar_ = -1;
        if (!hwnd_) create(instance);
        if (!hwnd_) return;
        InvalidateRect(hwnd_, nullptr, FALSE);
        ShowWindow(hwnd_, IsIconic(hwnd_) ? SW_RESTORE : SW_SHOW);
        SetForegroundWindow(hwnd_);
    }

    void close() { if (hwnd_) DestroyWindow(hwnd_); }

    /// Paints the whole window at its logical size; also used by the checks.
    static constexpr float Width = 440.0f, Height = 618.0f;
    void paint(Gdiplus::Graphics& g) const {
        using namespace ReportCard;
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        const ui::Theme& theme = ui::themeFor(source_.cat->outfit);
        g.Clear(theme.panelEdge);
        for (const Button& button : Buttons) {
            if (!visible(button.id)) continue;
            const bool selected = selectedTab() == button.id, hot = hovered_ == button.id;
            const bool enabled = canUse(button.id);
            const Gdiplus::Color face = selected ? theme.accent : (hot && enabled ? theme.line : theme.raised);
            rounded(g, button.x, button.y, button.w, button.h, 10, face);
            text(g, label(button.id), button.x + button.w * 0.5f, button.y + button.h * 0.5f - 9.5f, 13,
                 selected ? theme.panel : (enabled ? theme.text : ui::mix(theme.panel, theme.subtext, 0.5f)), face, selected, Align::Center);
        }
        rounded(g, CardX, CardY, ReportCard::Width, ReportCard::Height, 16, theme.panel);
        const auto state = g.Save();
        g.TranslateTransform(CardX, CardY);
        ReportCard::draw(g, *source_.tracker, *source_.settings, *source_.cat, page_, back_, hoveredBar_);
        g.Restore(state);
    }
    void preview(Source source, Page page) { source_ = source; page_ = page; back_ = 0; }

private:
    enum class Id { None, Day, Week, Achievements, Older, Newer, Copy, Save };
    struct Button { Id id; float x, y, w, h; };
    static constexpr float CardX = 20.0f, CardY = 60.0f;
    static constexpr Button Buttons[] = {
        {Id::Day, 20, 14, 126, 34},      {Id::Week, 157, 14, 126, 34}, {Id::Achievements, 294, 14, 126, 34},
        {Id::Older, 20, 572, 76, 34},    {Id::Newer, 104, 572, 76, 34},
        {Id::Copy, 224, 572, 94, 34},    {Id::Save, 326, 572, 94, 34},
    };
    static constexpr UINT_PTR RefreshTimer = 1;
    static constexpr float ExportScale = 2.5f;

    HWND hwnd_ = nullptr;
    Source source_{};
    Page page_ = Page::Day;
    int back_ = 0; // days or weeks before the current one
    int hoveredBar_ = -1;
    Id hovered_ = Id::None;
    bool copied_ = false;
    bool tracking_ = false;

    Id selectedTab() const { return page_ == Page::Day ? Id::Day : (page_ == Page::Week ? Id::Week : Id::Achievements); }
    bool visible(Id id) const { return page_ != Page::Achievements || (id != Id::Older && id != Id::Newer); }
    bool canUse(Id id) const {
        if (id == Id::Newer) return back_ > 0;
        if (id == Id::Older) return back_ < (page_ == Page::Day ? progress::HistoryDays - 1 : 1);
        return true;
    }
    const wchar_t* label(Id id) const {
        switch (id) {
            case Id::Day: return L"日报";
            case Id::Week: return L"周报";
            case Id::Achievements: return L"好感与成就";
            case Id::Older: return page_ == Page::Day ? L"前一天" : L"上一周";
            case Id::Newer: return page_ == Page::Day ? L"后一天" : L"下一周";
            case Id::Copy: return copied_ ? L"已复制" : L"复制图片";
            case Id::Save: return L"保存图片";
            case Id::None: break;
        }
        return L"";
    }

    float scale() const { return GetDpiForWindow(hwnd_) / 96.0f; }

    static SIZE outerSize(float scale, UINT dpi) {
        RECT bounds{0, 0, (LONG)std::lround(Width * scale), (LONG)std::lround(Height * scale)};
        AdjustWindowRectExForDpi(&bounds, Style, FALSE, 0, dpi);
        return {bounds.right - bounds.left, bounds.bottom - bounds.top};
    }
    static constexpr DWORD Style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;

    void create(HINSTANCE instance) {
        static bool registered = false;
        if (!registered) {
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = proc;
            wc.hInstance = instance;
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            wc.lpszClassName = L"SachiCatReportWindow";
            registered = RegisterClassExW(&wc) != 0;
        }
        // Open in the middle of the screen the pointer is on, at that screen's scale.
        POINT cursor{};
        GetCursorPos(&cursor);
        MONITORINFO monitor{sizeof(monitor)};
        GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &monitor);
        hwnd_ = CreateWindowExW(0, L"SachiCatReportWindow", L"SachiCat 猫猫档案", Style, monitor.rcWork.left, monitor.rcWork.top,
                                100, 100, nullptr, nullptr, instance, this);
        if (!hwnd_) return;
        const SIZE size = outerSize(scale(), GetDpiForWindow(hwnd_));
        const RECT& area = monitor.rcWork;
        SetWindowPos(hwnd_, nullptr, area.left + (area.right - area.left - size.cx) / 2,
                     std::max(area.top, area.top + (area.bottom - area.top - size.cy) / 2), size.cx, size.cy,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        SetTimer(hwnd_, RefreshTimer, 1000, nullptr);
    }

    Id buttonAt(float x, float y) const {
        for (const Button& button : Buttons) {
            if (visible(button.id) && canUse(button.id) && x >= button.x && x < button.x + button.w && y >= button.y && y < button.y + button.h)
                return button.id;
        }
        return Id::None;
    }

    void activate(Id id) {
        if (!visible(id) || !canUse(id)) return;
        copied_ = false;
        hoveredBar_ = -1;
        switch (id) {
            case Id::Day: page_ = Page::Day; back_ = 0; break;
            case Id::Week: page_ = Page::Week; back_ = 0; break;
            case Id::Achievements: page_ = Page::Achievements; back_ = 0; break;
            case Id::Older: ++back_; break;
            case Id::Newer: --back_; break;
            case Id::Copy: copied_ = copyPicture(); break;
            case Id::Save: savePicture(); break;
            case Id::None: break;
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
    }

    std::unique_ptr<Gdiplus::Bitmap> picture() const {
        using namespace Gdiplus;
        auto image = std::make_unique<Bitmap>((INT)(ReportCard::Width * ExportScale), (INT)(ReportCard::Height * ExportScale),
                                              PixelFormat32bppARGB);
        Graphics g(image.get());
        g.Clear(ui::themeFor(source_.cat->outfit).panel);
        g.ScaleTransform(ExportScale, ExportScale);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        ReportCard::draw(g, *source_.tracker, *source_.settings, *source_.cat, page_, back_);
        return image;
    }

    bool copyPicture() const {
        using namespace Gdiplus;
        const auto image = picture();
        const INT w = (INT)image->GetWidth(), h = (INT)image->GetHeight();
        // A bottom-up 24-bit DIB is what every chat and office app accepts from the clipboard.
        const DWORD stride = ((DWORD)w * 3 + 3) & ~3u;
        HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + (SIZE_T)stride * h);
        if (!memory) return false;
        auto* header = static_cast<BITMAPINFOHEADER*>(GlobalLock(memory));
        *header = {};
        header->biSize = sizeof(BITMAPINFOHEADER);
        header->biWidth = w;
        header->biHeight = h;
        header->biPlanes = 1;
        header->biBitCount = 24;
        header->biSizeImage = stride * h;
        BitmapData data{};
        const Rect area(0, 0, w, h);
        bool ok = image->LockBits(&area, ImageLockModeRead, PixelFormat32bppARGB, &data) == Ok;
        if (ok) {
            BYTE* out = reinterpret_cast<BYTE*>(header + 1);
            for (INT y = 0; y < h; ++y) {
                const BYTE* from = static_cast<const BYTE*>(data.Scan0) + (INT_PTR)data.Stride * (h - 1 - y);
                BYTE* to = out + (SIZE_T)stride * y;
                for (INT x = 0; x < w; ++x, from += 4, to += 3) {
                    to[0] = from[0];
                    to[1] = from[1];
                    to[2] = from[2];
                }
            }
            image->UnlockBits(&data);
        }
        GlobalUnlock(memory);
        if (ok && OpenClipboard(hwnd_)) {
            EmptyClipboard();
            ok = SetClipboardData(CF_DIB, memory) != nullptr;
            CloseClipboard();
        } else {
            ok = false;
        }
        if (!ok) GlobalFree(memory); // on success the clipboard owns it
        return ok;
    }

    void savePicture() const {
        const progress::Tracker& tracker = *source_.tracker;
        std::wstring name = L"SachiCat 好感与成就.png";
        if (page_ != Page::Achievements) {
            const int32_t first = page_ == Page::Day ? tracker.today.serial - back_
                                                     : progress::weekStart(tracker.today.serial) - 7 * back_;
            const progress::Date date = progress::dateFromSerial(first);
            wchar_t text[64];
            std::swprintf(text, 64, L"SachiCat %ls %04d-%02d-%02d.png", page_ == Page::Day ? L"打字日报" : L"打字周报",
                          date.year, date.month, date.day);
            name = text;
        }
        wchar_t path[MAX_PATH] = {};
        wcsncpy_s(path, name.c_str(), _TRUNCATE);
        const auto image = picture(); // the card as it looked when the button was pressed
        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof(dialog);
        dialog.hwndOwner = hwnd_;
        dialog.lpstrFilter = L"PNG 图片 (*.png)\0*.png\0";
        dialog.lpstrFile = path;
        dialog.nMaxFile = MAX_PATH;
        dialog.lpstrDefExt = L"png";
        dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
        if (!GetSaveFileNameW(&dialog)) return;
        constexpr CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
        if (image->Save(path, &png, nullptr) != Gdiplus::Ok)
            MessageBoxW(hwnd_, L"图片没有保存成功，请换一个文件夹再试。", L"SachiCat", MB_OK | MB_ICONWARNING);
    }

    void paintWindow() {
        PAINTSTRUCT paintInfo{};
        HDC dc = BeginPaint(hwnd_, &paintInfo);
        RECT client{};
        GetClientRect(hwnd_, &client);
        if (client.right > 0 && client.bottom > 0) {
            Gdiplus::Bitmap buffer(client.right, client.bottom, PixelFormat32bppPARGB);
            {
                Gdiplus::Graphics g(&buffer);
                g.ScaleTransform(client.right / Width, client.bottom / Height);
                paint(g);
            }
            Gdiplus::Graphics screen(dc);
            screen.DrawImage(&buffer, 0, 0, client.right, client.bottom);
        }
        EndPaint(hwnd_, &paintInfo);
    }

    void hover(float x, float y) {
        const Id button = buttonAt(x, y);
        const int bar = ReportCard::barAt(page_, x - CardX, y - CardY);
        if (button == hovered_ && bar == hoveredBar_) return;
        hovered_ = button;
        hoveredBar_ = bar;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }

    static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
        if (message == WM_NCCREATE) {
            auto* self = static_cast<ReportWindow*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
            self->hwnd_ = hwnd;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            return DefWindowProcW(hwnd, message, wParam, lParam);
        }
        auto* self = reinterpret_cast<ReportWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        return self ? self->handle(message, wParam, lParam) : DefWindowProcW(hwnd, message, wParam, lParam);
    }

    LRESULT handle(UINT message, WPARAM wParam, LPARAM lParam) {
        switch (message) {
            case WM_PAINT: paintWindow(); return 0;
            case WM_ERASEBKGND: return 1;
            case WM_TIMER:
                if (IsWindowVisible(hwnd_) && !IsIconic(hwnd_)) InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            case WM_MOUSEMOVE: {
                if (!tracking_) {
                    TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd_, 0};
                    tracking_ = TrackMouseEvent(&track) != FALSE;
                }
                hover(GET_X_LPARAM(lParam) / scale(), GET_Y_LPARAM(lParam) / scale());
                return 0;
            }
            case WM_MOUSELEAVE:
                tracking_ = false;
                hover(-1, -1);
                return 0;
            case WM_LBUTTONDOWN: activate(buttonAt(GET_X_LPARAM(lParam) / scale(), GET_Y_LPARAM(lParam) / scale())); return 0;
            case WM_KEYDOWN:
                if (wParam == VK_ESCAPE) close();
                else if (wParam == VK_LEFT) activate(Id::Older);
                else if (wParam == VK_RIGHT) activate(Id::Newer);
                else if (wParam == 'C' && GetKeyState(VK_CONTROL) < 0) activate(Id::Copy);
                else if (wParam == 'S' && GetKeyState(VK_CONTROL) < 0) activate(Id::Save);
                return 0;
            case WM_DPICHANGED: {
                const RECT* area = reinterpret_cast<const RECT*>(lParam);
                SetWindowPos(hwnd_, nullptr, area->left, area->top, area->right - area->left, area->bottom - area->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
                return 0;
            }
            case WM_NCDESTROY: {
                const HWND closing = hwnd_;
                KillTimer(closing, RefreshTimer);
                hwnd_ = nullptr;
                hovered_ = Id::None;
                tracking_ = copied_ = false;
                return DefWindowProcW(closing, message, wParam, lParam);
            }
        }
        return DefWindowProcW(hwnd_, message, wParam, lParam);
    }
};
