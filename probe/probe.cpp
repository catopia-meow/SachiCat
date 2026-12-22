// show: prints the system pointers as a new process sees them. set: makes and installs the cat ones, with every result.
#define NOMINMAX
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cstdio>
#include <string>
#include "../windows/src/CatCursors.hpp"
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")
static void describe(const char* tag, HCURSOR c) {
    ICONINFO i{};
    if (!c || !GetIconInfo(c, &i)) { printf("%s handle=%p no info err=%lu\n", tag, (void*)c, GetLastError()); return; }
    BITMAP b{}; GetObjectW(i.hbmColor ? i.hbmColor : i.hbmMask, sizeof b, &b);
    std::vector<BYTE> bits(b.bmWidth * b.bmHeight * 4);
    BITMAPINFO bi{}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), b.bmWidth, -b.bmHeight, 1, 32, BI_RGB};
    HDC dc = GetDC(nullptr); GetDIBits(dc, i.hbmColor ? i.hbmColor : i.hbmMask, 0, b.bmHeight, bits.data(), &bi, DIB_RGB_COLORS); ReleaseDC(nullptr, dc);
    unsigned h = 2166136261u; for (BYTE v : bits) h = (h ^ v) * 16777619u;
    printf("%s handle=%p %ldx%ld bpp=%d hot=%lu,%lu color=%d hash=%08x\n", tag, (void*)c, b.bmWidth, b.bmHeight, b.bmBitsPixel, i.xHotspot, i.yHotspot, i.hbmColor != nullptr, h);
}
int wmain(int argc, wchar_t** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const bool set = argc > 1 && !wcscmp(argv[1], L"set");
    printf("SM_CXCURSOR=%d dpi=%u size=%d\n", GetSystemMetrics(SM_CXCURSOR), GetDpiForSystem(), catcursors::pointerSize());
    if (set) {
        Gdiplus::GdiplusStartupInput in; ULONG_PTR t; Gdiplus::GdiplusStartup(&t, &in, nullptr);
        for (int i = 0; i < cursorart::ShapeCount; ++i) {
            SetLastError(0);
            HCURSOR c = catcursors::create((cursorart::Shape)i, CatCoatTheme::OrcaCat, EyeColorTheme::SoftAmber, catcursors::pointerSize());
            const DWORD made = GetLastError();
            describe("  made ", c);
            SetLastError(0);
            const BOOL ok = SetSystemCursor(c, catcursors::SystemIds[i]);
            printf("shape %d id %lu create err=%lu SetSystemCursor=%d err=%lu\n", i, catcursors::SystemIds[i], made, ok, GetLastError());
        }
    }
    for (DWORD id : catcursors::SystemIds) { char tag[16]; sprintf_s(tag, "%lu", id); describe(tag, LoadCursorW(nullptr, MAKEINTRESOURCEW(id))); }
    CURSORINFO ci{sizeof(ci)}; GetCursorInfo(&ci); printf("on screen flags=%lu ", ci.flags); describe("", ci.hCursor);
}
