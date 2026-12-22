#pragma once
#include <windows.h>
#include <cstring>
#include <vector>
#include "CursorArt.hpp"

// Swaps the Windows mouse pointers for the cat ones and puts the user's own back.
//
// The swap is made with SetSystemCursor, which only lasts for this sign-in session. The user's
// pointer choice in the registry is never touched, so asking Windows to load its pointers again
// (SPI_SETCURSORS) always brings back exactly what they had, custom schemes included.
namespace catcursors {

using cursorart::Shape;

/// System pointer replaced by each cursorart::Shape, in the same order (the OCR_ numbers in winuser.h).
constexpr DWORD SystemIds[cursorart::ShapeCount] = {
    32512, 32651, 32650, 32514, 32515, 32513, 32648, 32645, 32644, 32642, 32643, 32646, 32516, 32649};

/// Trial build only: a log beside the exe, to find out why the pointers did not change on one computer.
inline void trialLog(const std::wstring& text) {
    static const std::wstring path = [] {
        wchar_t exe[MAX_PATH * 2] = {};
        GetModuleFileNameW(nullptr, exe, MAX_PATH * 2 - 1);
        std::wstring p = exe;
        return p.substr(0, p.find_last_of(L'\\') + 1) + L"SachiCat-pointers.log";
    }();
    SYSTEMTIME t{}; GetLocalTime(&t);
    wchar_t stamp[64]; swprintf(stamp, 64, L"%02d:%02d:%02d.%03d [%lu] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, GetCurrentProcessId());
    const std::wstring line = stamp + text + L"\r\n";
    char utf8[2048]; const int n = WideCharToMultiByte(CP_UTF8, 0, line.c_str(), (int)line.size(), utf8, sizeof(utf8), nullptr, nullptr);
    HANDLE f = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD done; WriteFile(f, utf8, n, &done, nullptr); CloseHandle(f);
}
inline std::wstring arrowNow() {
    ICONINFO i{}; if (!GetIconInfo(LoadCursorW(nullptr, IDC_ARROW), &i)) return L"arrow: unreadable";
    BITMAP b{}; GetObjectW(i.hbmColor ? i.hbmColor : i.hbmMask, sizeof b, &b);
    if (i.hbmColor) DeleteObject(i.hbmColor); if (i.hbmMask) DeleteObject(i.hbmMask);
    CURSORINFO c{sizeof(c)}; GetCursorInfo(&c);
    return L"arrow " + std::to_wstring(b.bmWidth) + L"x" + std::to_wstring(b.bmHeight) + L" hot " + std::to_wstring(i.xHotspot) + L"," + std::to_wstring(i.yHotspot) +
           L" shownFlags " + std::to_wstring(c.flags) + (c.hCursor == LoadCursorW(nullptr, IDC_ARROW) ? L" (system arrow on screen)" : L"");
}

constexpr wchar_t GuardFlag[] = L"--cursor-guard";

inline POINT hotspotPixels(Shape shape, int size) {
    const auto h = cursorart::hotspot(shape);
    return {(LONG)(h.X * size / cursorart::Grid), (LONG)(h.Y * size / cursorart::Grid)};
}

/// Pointer size in pixels: the size chosen in Windows' accessibility settings times the display scale.
inline int pointerSize() {
    DWORD base = 32, bytes = sizeof(base);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Control Panel\\Cursors", L"CursorBaseSize", RRF_RT_REG_DWORD, nullptr, &base, &bytes) != ERROR_SUCCESS)
        base = 32;
    base = std::clamp<DWORD>(base, 32, 256);
    return std::clamp((int)(base * GetDpiForSystem() / 96), 32, 256);
}

inline void put(std::vector<BYTE>& out, const void* data, size_t size) {
    const BYTE* bytes = static_cast<const BYTE*>(data);
    out.insert(out.end(), bytes, bytes + size);
}
template <class T>
void put(std::vector<BYTE>& out, T value) { put(out, &value, sizeof(value)); }

/// One picture in the .cur file format.
inline std::vector<BYTE> curFile(const std::vector<DWORD>& premultiplied, int size, POINT hot) {
    const DWORD maskRow = ((size + 31) / 32) * 4, imageBytes = sizeof(BITMAPINFOHEADER) + size * size * 4 + maskRow * size;
    std::vector<BYTE> out;
    out.reserve(22 + imageBytes);
    put<WORD>(out, 0); put<WORD>(out, 2); put<WORD>(out, 1); // reserved, type "cursor", one picture
    put<BYTE>(out, (BYTE)size); put<BYTE>(out, (BYTE)size); put<WORD>(out, 0); // 256 is stored as 0
    put<WORD>(out, (WORD)hot.x); put<WORD>(out, (WORD)hot.y);
    put<DWORD>(out, imageBytes); put<DWORD>(out, 22);
    BITMAPINFOHEADER header{};
    header.biSize = sizeof(header);
    header.biWidth = size;
    header.biHeight = size * 2; // colour rows plus mask rows
    header.biPlanes = 1;
    header.biBitCount = 32;
    put(out, header);
    for (int y = size - 1; y >= 0; --y) for (int x = 0; x < size; ++x) {
        const DWORD v = premultiplied[(size_t)y * size + x], a = v >> 24;
        const auto plain = [&](int shift) { return a ? std::min<DWORD>(255, (((v >> shift) & 255) * 255 + a / 2) / a) : 0; };
        put<DWORD>(out, (a << 24) | (plain(16) << 16) | (plain(8) << 8) | plain(0));
    }
    std::vector<BYTE> mask((size_t)maskRow * size, 0);
    for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x)
        if (!(premultiplied[(size_t)(size - 1 - y) * size + x] >> 24)) mask[(size_t)y * maskRow + x / 8] |= 0x80 >> (x % 8);
    put(out, mask.data(), mask.size());
    return out;
}

/// Several pictures in the .ani file format, each shown for `ticks` sixtieths of a second.
inline std::vector<BYTE> aniFile(const std::vector<std::vector<BYTE>>& frames, DWORD ticks) {
    std::vector<BYTE> list;
    put(list, "fram", 4);
    for (const auto& frame : frames) {
        put(list, "icon", 4);
        put<DWORD>(list, (DWORD)frame.size());
        put(list, frame.data(), frame.size());
        if (frame.size() % 2) list.push_back(0);
    }
    std::vector<BYTE> out;
    put(out, "RIFF", 4); put<DWORD>(out, (DWORD)(4 + 8 + 36 + 8 + list.size())); put(out, "ACON", 4);
    put(out, "anih", 4); put<DWORD>(out, 36);
    const DWORD header[9] = {36, (DWORD)frames.size(), (DWORD)frames.size(), 0, 0, 0, 0, ticks, 1}; // 1: frames are .cur files
    put(out, header, sizeof(header));
    put(out, "LIST", 4); put<DWORD>(out, (DWORD)list.size());
    put(out, list.data(), list.size());
    return out;
}

inline HCURSOR create(Shape shape, CatCoatTheme coat, EyeColorTheme eyes, int size) {
    const POINT hot = hotspotPixels(shape, size);
    std::vector<std::vector<BYTE>> frames;
    for (int i = 0; i < cursorart::frameCount(shape); ++i)
        frames.push_back(curFile(cursorart::render(shape, coat, eyes, size, i), size, hot));
    if (cursorart::animated(shape)) {
        std::vector<BYTE> ani = aniFile(frames, 5);
        return CreateIconFromResourceEx(ani.data(), (DWORD)ani.size(), FALSE, 0x00030000, size, size, LR_DEFAULTCOLOR);
    }
    // A cursor resource is the hotspot followed by the picture without its file header.
    std::vector<BYTE> resource;
    put<WORD>(resource, (WORD)hot.x);
    put<WORD>(resource, (WORD)hot.y);
    put(resource, frames[0].data() + 22, frames[0].size() - 22);
    return CreateIconFromResourceEx(resource.data(), (DWORD)resource.size(), FALSE, 0x00030000, size, size, LR_DEFAULTCOLOR);
}

/// True while the system's normal arrow is the cat one: same click point and picture width.
inline bool arrowIsOurs(int size) {
    ICONINFO info{};
    if (!GetIconInfo(LoadCursorW(nullptr, IDC_ARROW), &info)) return false;
    BITMAP picture{};
    if (info.hbmColor) GetObjectW(info.hbmColor, sizeof(picture), &picture);
    const POINT hot = hotspotPixels(Shape::Arrow, size);
    if (info.hbmColor) DeleteObject(info.hbmColor);
    if (info.hbmMask) DeleteObject(info.hbmMask);
    return picture.bmWidth == size && (LONG)info.xHotspot == hot.x && (LONG)info.yHotspot == hot.y;
}

inline void restoreUserPointers() { SystemParametersInfoW(SPI_SETCURSORS, 0, nullptr, 0); }

/// Runs in a second, windowless copy of the app: waits for the first one to end, however that
/// happens, and brings the user's pointers back. Without it a crash or a forced quit would leave
/// the cat pointers in place until the next sign-in.
inline int runGuard(const wchar_t* handleText) {
    const HANDLE process = reinterpret_cast<HANDLE>((ULONG_PTR)_wcstoui64(handleText, nullptr, 10));
    trialLog(L"guard started");
    const DWORD waited = process ? WaitForSingleObject(process, INFINITE) : 99;
    trialLog(L"guard: wait ended " + std::to_wstring(waited) + L" err " + std::to_wstring(GetLastError()));
    if (waited != WAIT_OBJECT_0) return 1;
    restoreUserPointers();
    return 0;
}

class Pointers {
public:
    ~Pointers() { turnOff(); }

    /// Call often: does nothing unless the switch, the cat or the pointer size changed.
    void update(const CatSettings& settings) {
        const ULONGLONG t = GetTickCount64();
        if (t - loggedAt > 5000 && logLines < 40) {
            loggedAt = t; ++logLines;
            trialLog(std::wstring(L"switch ") + (settings.catCursors ? L"ON" : L"off") + L", " + arrowNow() + L", ours " + (on && arrowIsOurs(look.size) ? L"yes" : L"no") +
                     L", guard " + (guard ? (WaitForSingleObject(guard, 0) == WAIT_TIMEOUT ? L"alive" : L"ENDED") : L"none"));
        }
        if (!settings.catCursors) { turnOff(); return; }
        const Look wanted{settings.coatTheme, settings.eyeTheme, pointerSize()};
        if (on && !stale && wanted == look) {
            // Other programs and Windows itself can reload the pointers without telling anyone.
            const ULONGLONG now = GetTickCount64();
            if (now - checkedAt < 3000) return;
            checkedAt = now;
            if (arrowIsOurs(look.size)) return;
            trialLog(L"someone put other pointers back, swapping again: " + arrowNow());
        }
        if (!guard) startGuard();
        replaced = 0;
        lastError = 0;
        for (int i = 0; i < cursorart::ShapeCount; ++i) {
            // Windows takes over the pointer it is given, so it is only freed here when refused.
            const HCURSOR pointer = create(static_cast<Shape>(i), wanted.coat, wanted.eyes, wanted.size);
            if (pointer && SetSystemCursor(pointer, SystemIds[i])) { ++replaced; continue; }
            lastError = GetLastError();
            if (pointer) DestroyCursor(pointer);
        }
        look = wanted;
        on = true;
        trialLog(L"swapped " + std::to_wstring(replaced) + L"/14 err " + std::to_wstring(lastError) + L" size " + std::to_wstring(wanted.size) + L" dpi " + std::to_wstring(GetDpiForSystem()) +
                 L" SM_CXCURSOR " + std::to_wstring(GetSystemMetrics(SM_CXCURSOR)) + L" coat " + std::to_wstring((int)wanted.coat) + L"; " + arrowNow());
        stale = false;
        checkedAt = GetTickCount64();
    }

    /// Whether the last swap took effect, and the numbers to report when it did not.
    bool worked() const { return on && replaced == cursorart::ShapeCount && arrowIsOurs(look.size); }
    int replaced = 0;
    DWORD lastError = 0;

    /// Windows loaded its own pointers again (settings, display or session change).
    void refresh() { trialLog(L"refresh asked"); stale = true; }

    void turnOff() {
        if (!on) return;
        on = false;
        trialLog(L"turned off");
        if (guard) {
            TerminateProcess(guard, 0);
            CloseHandle(guard);
            guard = nullptr;
        }
        restoreUserPointers();
    }

private:
    struct Look {
        CatCoatTheme coat;
        EyeColorTheme eyes;
        int size;
        bool operator==(const Look& o) const { return coat == o.coat && eyes == o.eyes && size == o.size; }
    };

    void startGuard() {
        HANDLE self = nullptr;
        if (!DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &self, SYNCHRONIZE, TRUE, 0)) return;
        wchar_t exe[MAX_PATH * 2] = {};
        const DWORD length = GetModuleFileNameW(nullptr, exe, MAX_PATH * 2 - 1);
        std::wstring command = L"\"" + std::wstring(exe, length) + L"\" " + GuardFlag + L" " + std::to_wstring((ULONG_PTR)self);
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        startup.dwFlags = STARTF_FORCEOFFFEEDBACK;
        PROCESS_INFORMATION info{};
        if (length && CreateProcessW(exe, &command[0], nullptr, nullptr, TRUE, 0, nullptr, nullptr, &startup, &info)) {
            CloseHandle(info.hThread);
            guard = info.hProcess;
        }
        CloseHandle(self);
    }

    Look look{};
    bool on = false, stale = false;
    ULONGLONG checkedAt = 0, loggedAt = 0;
    int logLines = 0;
    HANDLE guard = nullptr;
};

} // namespace catcursors
