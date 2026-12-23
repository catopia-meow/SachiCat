#pragma once
#include <windows.h>
#include <dwmapi.h>
#include <vector>

// The window streaming software captures while live capture is on: a copy of the cat, off the screen.
//
// Capturing the desktop cat itself does not work well. It never takes the keyboard focus
// (WS_EX_NOACTIVATE), and Windows Graphics Capture (WGC) refuses such windows. WGC also draws a yellow
// border around the window it captures, which Windows 10 does not let the capturing program turn off;
// here the border is off the screen too.
class CaptureWindow {
public:
    /// "Chrome" is in the name for OBS: its Window Capture on "Automatic" uses WGC only for class names
    /// with "Chrome" or "Mozilla" in them. Others get BitBlt, which shows transparent windows as black.
    static constexpr const wchar_t* ClassName = L"KuroCatChromeCaptureWindowClass";

    CaptureWindow() = default;
    CaptureWindow(const CaptureWindow&) = delete;
    CaptureWindow& operator=(const CaptureWindow&) = delete;
    ~CaptureWindow() { close(); }

    /// True once after the user closed the window, for example from Alt+Tab.
    bool takeCloseRequest() {
        const bool requested = closeRequested_;
        closeRequested_ = false;
        return requested;
    }

    void close() {
        if (hwnd_) DestroyWindow(hwnd_);
        if (owner_) DestroyWindow(owner_);
        hwnd_ = owner_ = nullptr;
        pixels_.clear();
    }

    void setVisible(bool visible) {
        if (hwnd_ && (IsWindowVisible(hwnd_) != FALSE) != visible) ShowWindow(hwnd_, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
    }

    /// Shows one frame: `source` holds premultiplied 32-bit pixels, top row first, also at `bits`.
    void present(HDC source, const void* bits, int width, int height, bool green) {
        if (hwnd_ && green != green_) close();
        if (!hwnd_ && !open(width, height, green)) return;
        if (green) {
            presentGreen(static_cast<const DWORD*>(bits), width, height);
        } else {
            POINT at{Left, Top}, from{0, 0};
            SIZE size{width, height};
            BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            HDC screen = GetDC(nullptr);
            UpdateLayeredWindow(hwnd_, screen, &at, &size, source, &from, 0, &blend, ULW_ALPHA);
            ReleaseDC(nullptr, screen);
        }
        setVisible(true);
    }

    /// WGC needs a window that can take the focus, so Windows may give it the focus after another program
    /// closes, and the user can pick it in Alt+Tab. Hands the focus to the next window worth having it.
    void passFocusOn() {
        if (!hwnd_ || GetForegroundWindow() != hwnd_) return;
        HWND next = GetWindow(hwnd_, GW_HWNDNEXT);
        while (next && !canTakeFocus(next)) next = GetWindow(next, GW_HWNDNEXT);
        SetForegroundWindow(next ? next : GetShellWindow());
        SetWindowPos(hwnd_, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }

private:
    static constexpr int Left = -20000, Top = -20000; // beyond any monitor layout

    HWND hwnd_ = nullptr;
    HWND owner_ = nullptr;
    bool green_ = false;
    bool closeRequested_ = false;
    int width_ = 0, height_ = 0;
    std::vector<DWORD> pixels_; // the last green frame

    static bool canTakeFocus(HWND window) {
        if (!IsWindowVisible(window) || !IsWindowEnabled(window) || IsIconic(window)) return false;
        if (GetWindowLongPtrW(window, GWL_EXSTYLE) & (WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW)) return false;
        DWORD cloaked = 0; // suspended store apps and windows on other virtual desktops
        DwmGetWindowAttribute(window, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
        return cloaked == 0;
    }

    bool open(int width, int height, bool green) {
        const HINSTANCE instance = GetModuleHandleW(nullptr);
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = windowProc;
        wc.hInstance = instance;
        wc.lpszClassName = ClassName;
        RegisterClassExW(&wc); // fails harmlessly when it is registered already
        // A hidden owner keeps the window off the taskbar. A tool window would too, but WGC refuses those.
        owner_ = CreateWindowExW(0, L"STATIC", nullptr, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
        hwnd_ = CreateWindowExW(WS_EX_LAYERED, ClassName, L"SachiCat", WS_POPUP,
                                Left, Top, width, height, owner_, nullptr, instance, this);
        if (!hwnd_) {
            close();
            return false;
        }
        // The green one is painted instead of using UpdateLayeredWindow, so that BitBlt capture sees it too.
        // It still has to be layered: Windows drops what other windows paint off the screen.
        if (green) SetLayeredWindowAttributes(hwnd_, 0, 255, LWA_ALPHA);
        SetWindowPos(hwnd_, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        green_ = green;
        width_ = width;
        height_ = height;
        return true;
    }

    void presentGreen(const DWORD* source, int width, int height) {
        if (width != width_ || height != height_) {
            width_ = width;
            height_ = height;
            SetWindowPos(hwnd_, nullptr, Left, Top, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
        }
        setVisible(true);
        pixels_.resize((size_t)width * height);
        for (size_t i = 0; i < pixels_.size(); ++i) {
            const DWORD pixel = source[i]; // premultiplied, so green only fills what the cat leaves open
            pixels_[i] = 0xFF000000 | ((pixel & 0x00FFFFFF) + ((255 - (pixel >> 24)) << 8));
        }
        HDC dc = GetDC(hwnd_);
        paint(dc);
        ReleaseDC(hwnd_, dc);
    }

    void paint(HDC dc) const {
        if (pixels_.empty()) return;
        BITMAPINFO info{};
        info.bmiHeader = {sizeof(BITMAPINFOHEADER), width_, -height_, 1, 32, BI_RGB};
        SetDIBitsToDevice(dc, 0, 0, width_, height_, 0, 0, 0, height_, pixels_.data(), &info, DIB_RGB_COLORS);
    }

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
        if (message == WM_NCCREATE) {
            SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                              reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams));
        }
        auto* self = reinterpret_cast<CaptureWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (self && message == WM_CLOSE) {
            self->closeRequested_ = true;
            return 0;
        }
        if (self && message == WM_PAINT) {
            PAINTSTRUCT area{};
            HDC dc = BeginPaint(hwnd, &area);
            self->paint(dc);
            EndPaint(hwnd, &area);
            return 0;
        }
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
};
