#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <string>
#include "CatMenu.hpp"
#include "CatPhysics.hpp"
#include "CatRenderer.hpp"
#include "FocusTimer.hpp"
#include "Stats.hpp"
#include "UiTheme.hpp"

// The focus companion: runs focus::Timer, poses the cat for each phase, and draws the small
// countdown and speech bubble. macOS counterpart: Sources/Focus.swift.
namespace focus {

// Menu ids live in their own range so they never collide with MenuCmd in main.cpp.
enum Command : UINT {
    CMD_FIRST = 1300,
    CMD_START_STOP = CMD_FIRST,
    CMD_PAUSE,
    CMD_SKIP_BREAK,
    CMD_SHOW_TIMER,
    CMD_SOUND,
    CMD_LENGTH_FIRST = 1320, // + index into Lengths
    CMD_DRINK_FIRST = 1340,  // + index into Intervals
    CMD_SIT_FIRST = 1360,    // + index into Intervals
    CMD_LAST = 1379
};

struct Length { int focus, rest; };
constexpr Length Lengths[] = {{25, 5}, {45, 10}, {60, 15}};
constexpr int Intervals[] = {0, 30, 45, 60, 90};

/// Seconds since any keyboard or mouse input, including input to windows that run as administrator.
inline double idleSeconds() {
    LASTINPUTINFO last{sizeof(last)};
    return GetLastInputInfo(&last) ? (GetTickCount() - last.dwTime) / 1000.0 : 0.0;
}

struct Notice {
    std::wstring title, detail;
    bool chime = false;
    explicit operator bool() const { return !title.empty(); }
};

class Companion {
public:
    Settings settings;
    Timer timer;

    void load() {
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\KuroCat", 0, KEY_READ, &key) != ERROR_SUCCESS) return;
        const auto read = [key](const wchar_t* name, int fallback, int low, int high) {
            DWORD value = 0, size = sizeof(value), type = 0;
            if (RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<BYTE*>(&value), &size) != ERROR_SUCCESS ||
                type != REG_DWORD) return fallback;
            return static_cast<int>(std::clamp<DWORD>(value, low, high));
        };
        settings.focusMinutes = read(L"FocusMinutes", settings.focusMinutes, 1, 180);
        settings.breakMinutes = read(L"FocusBreakMinutes", settings.breakMinutes, 1, 60);
        settings.drinkMinutes = read(L"DrinkReminderMinutes", settings.drinkMinutes, 0, 240);
        settings.sitMinutes = read(L"SitReminderMinutes", settings.sitMinutes, 0, 240);
        settings.sound = read(L"FocusSound", settings.sound, 0, 1) != 0;
        settings.showTimer = read(L"FocusShowTimer", settings.showTimer, 0, 1) != 0;
        wchar_t day[32] = {};
        DWORD type = 0, size = sizeof(day) - sizeof(wchar_t);
        if (RegQueryValueExW(key, L"FocusDay", nullptr, &type, reinterpret_cast<BYTE*>(day), &size) == ERROR_SUCCESS && type == REG_SZ) {
            day_ = day;
            rounds_ = read(L"FocusRounds", 0, 0, 100000);
            minutes_ = read(L"FocusTotalMinutes", 0, 0, 100000);
        }
        RegCloseKey(key);
    }

    int roundsToday() const { return day_ == stats::today() ? rounds_ : 0; }
    int minutesToday() const { return day_ == stats::today() ? minutes_ : 0; }

    /// Call often; it does its work about twice a second. Returns a message when one is due.
    Notice update(double now, CatPhysics& physics, bool arcade) {
        if (now < nextUpdate_) return {};
        nextUpdate_ = now + 0.5;
        const int roundMinutes = lengthOfRound_;
        const Tick tick = timer.tick(settings, now, idleSeconds());
        Notice notice;
        switch (tick.event) {
            case Event::FocusDone:
                recordRound(roundMinutes);
                if (physics.resting() && !physics.ignoring()) physics.wakeUp();
                physics.startStretch();
                napAt_ = now + NapDelay;
                notice = say(now, L"专注完成，休息 " + std::to_wstring(settings.breakMinutes) + L" 分钟",
                             tick.drink ? L"喝口水，起来走走" : L"起来走走，看看远处", BreakBubble, true);
                break;
            case Event::BreakDone:
                endNap(physics);
                physics.startStretch();
                notice = say(now, L"休息结束", L"动动键盘或鼠标，就开始下一轮", BreakBubble, true);
                break;
            case Event::FocusStarted:
                beginRound(now, physics);
                break;
            case Event::Remind:
                if (!physics.resting()) physics.startStretch();
                notice = tick.drink && tick.sit ? say(now, L"歇一歇吧", L"喝口水，起来走走", ReminderBubble, true)
                       : tick.drink             ? say(now, L"该喝水啦", L"喝一口再继续吧", ReminderBubble, true)
                                                : say(now, L"坐了好久啦", L"起来走走，活动一下", ReminderBubble, true);
                break;
            case Event::Expired:
            case Event::None:
                break;
        }
        if (napAt_ > 0.0 && now >= napAt_) {
            napAt_ = 0.0;
            if (timer.phase() == Phase::Break && !arcade && physics.usingDesk()) {
                physics.goToSleep();
                napping_ = true;
            }
        }
        if (!physics.resting()) napping_ = false;
        physics.quietCompanion = timer.focusing();
        return notice;
    }

    /// Returns false when the command is not one of ours.
    bool run(UINT command, double now, CatPhysics& physics) {
        if (command < CMD_FIRST || command > CMD_LAST) return false;
        if (command == CMD_START_STOP) {
            if (timer.phase() == Phase::Off) {
                timer.start(settings, now);
                beginRound(now, physics);
            } else {
                timer.stop();
                endNap(physics);
                bubbleUntil_ = 0.0;
            }
        } else if (command == CMD_PAUSE) {
            timer.togglePause();
        } else if (command == CMD_SKIP_BREAK) {
            timer.skipBreak(settings, now);
            beginRound(now, physics);
        } else if (command == CMD_SHOW_TIMER) {
            settings.showTimer = !settings.showTimer;
        } else if (command == CMD_SOUND) {
            settings.sound = !settings.sound;
        } else if (command >= CMD_SIT_FIRST) {
            if (command - CMD_SIT_FIRST < std::size(Intervals)) settings.sitMinutes = Intervals[command - CMD_SIT_FIRST];
            timer.restartSit();
        } else if (command >= CMD_DRINK_FIRST) {
            if (command - CMD_DRINK_FIRST < std::size(Intervals)) settings.drinkMinutes = Intervals[command - CMD_DRINK_FIRST];
            timer.restartDrink();
        } else if (command >= CMD_LENGTH_FIRST && command - CMD_LENGTH_FIRST < std::size(Lengths)) {
            // A round that is already running keeps its length; the next one uses the new choice.
            settings.focusMinutes = Lengths[command - CMD_LENGTH_FIRST].focus;
            settings.breakMinutes = Lengths[command - CMD_LENGTH_FIRST].rest;
        }
        physics.quietCompanion = timer.focusing();
        saveSettings();
        return true;
    }

    /// The big button at the top of the menu.
    void appendTile(HMENU menu) const {
        const bool running = timer.phase() != Phase::Off;
        catmenu::add(menu, catmenu::Kind::Tile, CMD_START_STOP, running ? L"结束专注" : L"专注", running ? MF_CHECKED : 0,
                     catmenu::FocusIcon);
    }

    /// One panel, because the styled menu has a single level of submenus.
    void appendMenu(HMENU parent) const {
        using catmenu::Kind;
        using catmenu::add;
        const auto on = [](bool value) -> UINT { return value ? MF_CHECKED : 0; };
        HMENU menu = CreatePopupMenu();
        add(menu, Kind::Caption, 0, statusText());
        if (timer.phase() == Phase::Off) add(menu, Kind::Row, CMD_START_STOP, L"开始专注\t" + std::to_wstring(settings.focusMinutes) + L" 分钟");
        if (timer.phase() == Phase::Focus) add(menu, Kind::Row, CMD_PAUSE, timer.paused() ? L"继续" : L"暂停");
        if (timer.phase() == Phase::Break) add(menu, Kind::Row, CMD_SKIP_BREAK, L"跳过休息");
        if (timer.phase() != Phase::Off) add(menu, Kind::Row, CMD_START_STOP, L"结束专注");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        add(menu, Kind::Caption, 0, L"每轮时长\t专注 " + std::to_wstring(settings.focusMinutes) + L" 分，休息 " +
                                    std::to_wstring(settings.breakMinutes) + L" 分");
        for (UINT i = 0; i < std::size(Lengths); ++i)
            add(menu, Kind::Segment, CMD_LENGTH_FIRST + i, std::to_wstring(Lengths[i].focus) + L" + " + std::to_wstring(Lengths[i].rest),
                on(settings.focusMinutes == Lengths[i].focus && settings.breakMinutes == Lengths[i].rest));
        appendIntervals(menu, L"喝水提醒", CMD_DRINK_FIRST, settings.drinkMinutes);
        appendIntervals(menu, L"久坐提醒", CMD_SIT_FIRST, settings.sitMinutes);
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        add(menu, Kind::Toggle, CMD_SHOW_TIMER, L"在小猫旁显示剩余时间", on(settings.showTimer));
        add(menu, Kind::Toggle, CMD_SOUND, L"提示音", on(settings.sound));
        const bool counting = timer.phase() == Phase::Focus || timer.phase() == Phase::Break;
        const std::wstring title = counting ? L"专注陪伴\t还剩 " + std::to_wstring(timer.minutesLeft()) + L" 分钟" : L"专注陪伴";
        AppendMenuW(parent, MF_POPUP, reinterpret_cast<UINT_PTR>(menu), title.c_str());
    }

    /// Draws over the finished cat, in the same 360 x 320 canvas units.
    void draw(Gdiplus::Graphics& g, double now, const ui::Theme& theme) const {
        const float shown = bubbleOpacity(now);
        if (shown > 0.01f) drawBubble(g, theme, shown);
        else if (settings.showTimer && (timer.phase() == Phase::Focus || timer.phase() == Phase::Break)) drawCountdown(g, theme);
    }

    /// True while a speech bubble is up.
    bool speaking(double now) const { return now < bubbleUntil_; }

private:
    static constexpr double NapDelay = 6.0; // long enough for the stretch to finish
    static constexpr double BreakBubble = 15.0;
    static constexpr double ReminderBubble = 10.0;
    static constexpr double StartBubble = 4.0;

    void beginRound(double now, CatPhysics& physics) {
        lengthOfRound_ = settings.focusMinutes;
        napAt_ = 0.0;
        napping_ = false;
        if (physics.resting() && !physics.ignoring()) physics.wakeUp();
        say(now, L"开始专注", L"我在这儿陪你", StartBubble, false);
    }

    /// Only wakes the cat from the nap that the break started, never from one the user asked for.
    void endNap(CatPhysics& physics) {
        napAt_ = 0.0;
        if (napping_ && physics.resting()) physics.wakeUp();
        napping_ = false;
    }

    Notice say(double now, std::wstring title, std::wstring detail, double seconds, bool chime) {
        title_ = title;
        detail_ = detail;
        bubbleFrom_ = now;
        bubbleUntil_ = now + seconds;
        return {std::move(title), std::move(detail), chime && settings.sound};
    }

    float bubbleOpacity(double now) const {
        if (now >= bubbleUntil_) return 0.0f;
        return static_cast<float>(std::clamp(std::min((now - bubbleFrom_) / 0.18, (bubbleUntil_ - now) / 0.35), 0.0, 1.0));
    }

    std::wstring statusText() const {
        const std::wstring left = L"\t还剩 " + std::to_wstring(timer.minutesLeft()) + L" 分钟";
        switch (timer.phase()) {
            case Phase::Focus: return (timer.paused() ? L"已暂停" : L"专注中") + left;
            case Phase::Break: return L"休息中" + left;
            case Phase::Ready: return L"休息结束，动动键盘或鼠标继续";
            case Phase::Off: break;
        }
        return L"今日专注\t" + std::to_wstring(roundsToday()) + L" 轮，" + std::to_wstring(minutesToday()) + L" 分钟";
    }

    static void appendIntervals(HMENU menu, const wchar_t* title, UINT first, int current) {
        using catmenu::Kind;
        catmenu::add(menu, Kind::Caption, 0, std::wstring(title) + (current ? L"\t每 " + std::to_wstring(current) + L" 分钟" : L"\t关闭"));
        for (UINT i = 0; i < std::size(Intervals); ++i)
            catmenu::add(menu, Kind::Segment, first + i, Intervals[i] ? std::to_wstring(Intervals[i]) : L"关",
                         Intervals[i] == current ? MF_CHECKED : 0);
    }

    void recordRound(int minutes) {
        const std::wstring today = stats::today();
        if (day_ != today) { day_ = today; rounds_ = minutes_ = 0; }
        ++rounds_;
        minutes_ += minutes;
        HKEY key = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\KuroCat", 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
        RegSetValueExW(key, L"FocusDay", 0, REG_SZ, reinterpret_cast<const BYTE*>(day_.c_str()),
                       static_cast<DWORD>((day_.size() + 1) * sizeof(wchar_t)));
        write(key, L"FocusRounds", rounds_);
        write(key, L"FocusTotalMinutes", minutes_);
        RegCloseKey(key);
    }

    void saveSettings() const {
        HKEY key = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\KuroCat", 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
        write(key, L"FocusMinutes", settings.focusMinutes);
        write(key, L"FocusBreakMinutes", settings.breakMinutes);
        write(key, L"DrinkReminderMinutes", settings.drinkMinutes);
        write(key, L"SitReminderMinutes", settings.sitMinutes);
        write(key, L"FocusSound", settings.sound);
        write(key, L"FocusShowTimer", settings.showTimer);
        RegCloseKey(key);
    }

    static void write(HKEY key, const wchar_t* name, int value) {
        const DWORD data = static_cast<DWORD>(value);
        RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&data), sizeof(data));
    }

    static Gdiplus::Color fade(Gdiplus::Color c, float opacity) {
        return Gdiplus::Color(static_cast<BYTE>(c.GetA() * opacity), c.GetR(), c.GetG(), c.GetB());
    }
    /// The same outline as the key bubbles.
    static Gdiplus::Color outline(const ui::Theme& theme) { return theme.christmas ? theme.capEdge : ui::rgb(0x26262B); }

    static float scaleOf(const Gdiplus::Graphics& g) {
        Gdiplus::Matrix transform;
        g.GetTransform(&transform);
        Gdiplus::REAL m[6];
        transform.GetElements(m);
        return m[0] > 0.0f ? m[0] : 1.0f;
    }
    /// Next to a small cat the bubble and the countdown keep their full size, so they stay readable.
    static float fullSize(const Gdiplus::Graphics& g) { return std::clamp(1.0f / scaleOf(g), 1.0f, 2.0f); }
    static void enlarge(Gdiplus::Graphics& g, float x, float y, float grow) {
        g.TranslateTransform(x, y);
        g.ScaleTransform(grow, grow);
        g.TranslateTransform(-x, -y);
    }
    /// At least 12 pixels where the box allows it.
    static float readable(const Gdiplus::Graphics& g, float size) { return std::clamp(12.0f / scaleOf(g), size, size * 1.2f); }

    /// One centred line. ui::Text needs a solid background, so only a fading line goes through GDI+.
    static void drawLine(Gdiplus::Graphics& g, const std::wstring& text, float size, bool bold, Gdiplus::Color ink, Gdiplus::Color back,
                         const Gdiplus::RectF& box, float opacity = 1.0f) {
        using namespace Gdiplus;
        if (opacity >= 1.0f) return ui::Text(g, size, bold).draw(text, ink, back, box, StringAlignmentCenter);
        const auto state = g.Save();
        g.SetPixelOffsetMode(PixelOffsetModeNone);
        StringFormat centred(StringFormatFlagsNoWrap);
        centred.SetAlignment(StringAlignmentCenter);
        centred.SetLineAlignment(StringAlignmentCenter);
        SolidBrush brush(fade(ink, opacity));
        g.DrawString(text.c_str(), -1, &CatRenderer::cachedFont(L"Microsoft YaHei UI", size, bold ? FontStyleBold : FontStyleRegular), box, &centred, &brush);
        g.Restore(state);
    }

    void drawBubble(Gdiplus::Graphics& g, const ui::Theme& theme, float opacity) const {
        using namespace Gdiplus;
        float titleSize = 0.0f, detailSize = 0.0f, width = 0.0f;
        const auto state = g.Save();
        // Letters are rounded to whole pixels, so the width is only known at the final size: shrink until it fits the window.
        for (float grow = fullSize(g);; grow = std::max(1.0f, grow - 0.06f)) {
            const auto before = g.Save();
            enlarge(g, CatPhysics::SeatAnchor.x, 4.0f, grow);
            titleSize = readable(g, 12.0f);
            detailSize = readable(g, 10.5f);
            width = std::max(ui::Text(g, titleSize, true).measure(title_).Width, ui::Text(g, detailSize).measure(detail_).Width) + 22.0f;
            if (width * grow <= 340.0f || grow <= 1.0f) break;
            g.Restore(before);
        }
        const float height = 38.0f, centre = CatPhysics::SeatAnchor.x, top = 4.0f;
        GraphicsPath shape;
        shape.SetFillMode(FillModeWinding);
        ui::roundRect(shape, centre - width * 0.5f, top, width, height, 9.0f);
        const PointF tail[] = {{centre - 6.0f, top + height}, {centre, top + height + 7.0f}, {centre + 6.0f, top + height}};
        SolidBrush paper(fade(theme.cap, opacity));
        Pen rim(fade(outline(theme), opacity), 1.45f);
        g.DrawPath(&rim, &shape);
        g.FillPath(&paper, &shape);
        g.FillPolygon(&paper, tail, 3);
        g.DrawLines(&rim, tail, 3);
        drawLine(g, title_, titleSize, true, theme.capInk, theme.cap, RectF(centre - width * 0.5f, top + 2.0f, width, 17.0f), opacity);
        drawLine(g, detail_, detailSize, false, ui::mix(theme.cap, theme.capInk, 0.68f), theme.cap,
                 RectF(centre - width * 0.5f, top + 20.0f, width, 16.0f), opacity);
        g.Restore(state);
    }

    /// A ring that empties as time passes, with whole minutes so nothing ticks in the corner of your eye.
    void drawCountdown(Gdiplus::Graphics& g, const ui::Theme& theme) const {
        using namespace Gdiplus;
        const float strength = timer.paused() ? 0.5f : 1.0f; // paler while paused; the paper stays solid for the text
        const auto tint = [&](Color c) { return ui::mix(theme.cap, c, strength); };
        const float left = 250.0f, top = 46.0f, width = 58.0f, height = 22.0f;
        const auto state = g.Save();
        enlarge(g, left + 12.0f, top, fullSize(g));
        GraphicsPath shape;
        ui::roundRect(shape, left, top, width, height, 11.0f);
        SolidBrush paper(theme.cap);
        Pen rim(tint(outline(theme)), 1.2f);
        g.FillPath(&paper, &shape);
        g.DrawPath(&rim, &shape);
        const RectF ring(left + 6.0f, top + 5.5f, 11.0f, 11.0f);
        Pen track(tint(ui::mix(theme.cap, theme.capEdge, 0.7f)), 2.6f);
        const bool focusing = timer.phase() == Phase::Focus;
        Pen remaining(tint(focusing ? theme.lit : ui::mix(theme.cap, theme.capInk, 0.45f)), 2.6f);
        g.DrawEllipse(&track, ring);
        g.DrawArc(&remaining, ring, -90.0f, 360.0f * timer.fraction());
        drawLine(g, std::to_wstring(timer.minutesLeft()) + L" 分", readable(g, 10.5f), true, tint(theme.capInk), theme.cap,
                 RectF(left + 18.0f, top + 1.0f, width - 22.0f, height - 2.0f));
        g.Restore(state);
    }

    std::wstring day_;
    int rounds_ = 0, minutes_ = 0;
    int lengthOfRound_ = 0;
    double nextUpdate_ = 0.0;
    double napAt_ = 0.0;
    bool napping_ = false;
    std::wstring title_, detail_;
    double bubbleFrom_ = 0.0, bubbleUntil_ = 0.0;
};

} // namespace focus
