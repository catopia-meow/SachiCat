#pragma once
#include <string>
#include "CatRenderer.hpp"
#include "Progress.hpp"
#include "ProgressArt.hpp"
#include "UiTheme.hpp"

// The shareable cards (today, this week, achievements) and the notice above the cat. Layout and
// wording match Sources/ReportCard.swift; change both together.
namespace ReportCard {
using ProgressArt::rgb;
using namespace progress;

constexpr unsigned int Backdrop = 0xC9CEC4; // behind the cat, so black and white cats both stand out

constexpr float Width = 400.0f, Height = 500.0f;
constexpr float ChartLeft = 24.0f, ChartTop = 330.0f, ChartWidth = 352.0f, ChartHeight = 88.0f;

enum class Page { Day, Week, Achievements };
enum class Align { Left, Center, Right };

inline Gdiplus::Color faded(Gdiplus::Color c, float alpha) {
    return Gdiplus::Color((BYTE)(c.GetA() * alpha + 0.5f), c.GetR(), c.GetG(), c.GetB());
}

/// Text without a solid colour behind it. Whole-pixel offsets keep its strokes from spreading over two rows.
inline void floatingText(Gdiplus::Graphics& g, const std::wstring& value, float x, float y, float size, Gdiplus::Color ink,
                         bool bold = false, Align align = Align::Left) {
    using namespace Gdiplus;
    const Font& font = CatRenderer::cachedFont(L"Microsoft YaHei UI", size, bold ? FontStyleBold : FontStyleRegular);
    const StringFormat* format = StringFormat::GenericTypographic();
    RectF box;
    g.MeasureString(value.c_str(), -1, &font, PointF(0, 0), format, &box);
    if (align == Align::Center) x -= box.Width * 0.5f;
    if (align == Align::Right) x -= box.Width;
    SolidBrush brush(ink);
    const PixelOffsetMode offset = g.GetPixelOffsetMode();
    g.SetPixelOffsetMode(PixelOffsetModeNone);
    g.DrawString(value.c_str(), -1, &font, PointF(x, y), format, &brush);
    g.SetPixelOffsetMode(offset);
}

/// Text whose line starts at `y`. A Graphics set to ClearType (the window on screen) gets the interface's sharp text,
/// for which `back` is the solid colour behind it. Pictures to share get grey edges, which look right on any screen.
inline void text(Gdiplus::Graphics& g, const std::wstring& value, float x, float y, float size, Gdiplus::Color ink, Gdiplus::Color back,
                 bool bold = false, Align align = Align::Left) {
    using namespace Gdiplus;
    if (g.GetTextRenderingHint() == TextRenderingHintClearTypeGridFit) {
        const ui::Text sharp(g, size, bold);
        const SizeF box = sharp.measure(value);
        const float left = align == Align::Center ? x - box.Width * 0.5f : (align == Align::Right ? x - box.Width : x);
        sharp.draw(value, ink, back, RectF(left, y, box.Width, box.Height));
        return;
    }
    floatingText(g, value, x, y, size, ink, bold, align);
}

inline void rounded(Gdiplus::Graphics& g, float x, float y, float w, float h, float radius, Gdiplus::Color color) {
    using namespace Gdiplus;
    const float d = std::min({radius * 2, w, h});
    if (d <= 0) return;
    GraphicsPath path;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
    SolidBrush brush(color);
    g.FillPath(&brush, &path);
}

inline std::wstring dateText(int32_t serial, bool withWeekday) {
    constexpr const wchar_t* names[] = {L"周一", L"周二", L"周三", L"周四", L"周五", L"周六", L"周日"};
    const Date date = dateFromSerial(serial);
    std::wstring result = std::to_wstring(date.month) + L"月" + std::to_wstring(date.day) + L"日";
    if (withWeekday) result += std::wstring(L" ") + names[weekday(serial)];
    return result;
}

/// The cat at its desk, in the skin and clothes it wears now.
inline void portrait(Gdiplus::Graphics& g, const CatSettings& settings, const CatPhysics& cat, float x, float y, float w, float h) {
    using namespace Gdiplus;
    rounded(g, x, y, w, h, 14, rgb(Backdrop));
    CatSettings pose = settings;
    pose.tabletMode = pose.autoDeskMode = false;
    const auto state = g.Save();
    const float scale = 0.60f;
    g.TranslateTransform(x + w * 0.5f - 192.0f * scale, y + h - 306.0f * scale);
    g.ScaleTransform(scale, scale);
    CatPhysics physics;
    physics.accessory = cat.accessory;
    physics.outfit = cat.outfit;
    CatRenderer::draw(g, physics, pose);
    g.Restore(state);
}

struct Summary {
    int keys = 0, pets = 0, treats = 0, peakKpm = 0, activeDays = 0;
};

inline Summary summarize(const Tracker& tracker, int32_t first, int days) {
    Summary total;
    for (int i = 0; i < days; ++i) {
        const DayRecord day = tracker.day(first + i);
        total.keys += day.keys;
        total.pets += day.pets;
        total.treats += day.treats;
        total.peakKpm = std::max<int>(total.peakKpm, day.peakKpm);
        total.activeDays += day.active();
    }
    return total;
}

inline int barCount(Page page) { return page == Page::Day ? 24 : (page == Page::Week ? 7 : 0); }

/// The bar whose column is under a point on the card, or -1.
inline int barAt(Page page, float x, float y) {
    const int count = barCount(page);
    if (count == 0 || x < ChartLeft || x >= ChartLeft + ChartWidth || y < ChartTop - 10 || y > ChartTop + ChartHeight + 16) return -1;
    return std::min(count - 1, (int)((x - ChartLeft) / (ChartWidth / count)));
}

inline void chart(Gdiplus::Graphics& g, const ui::Theme& theme, const Tracker& tracker, Page page, int32_t first, int hovered) {
    using namespace Gdiplus;
    const int count = barCount(page);
    int values[24] = {};
    int best = 0;
    for (int i = 0; i < count; ++i) {
        values[i] = page == Page::Day ? tracker.day(first).hours[i] : tracker.day(first + i).keys;
        if (values[i] > values[best]) best = i;
    }
    const auto barName = [&](int i) {
        return page == Page::Day ? std::to_wstring(i) + L" 点" : dateText(first + i, true);
    };
    text(g, page == Page::Day ? L"每小时击键" : L"每天击键", ChartLeft, ChartTop - 34, 12, theme.text, theme.panel, true);
    if (values[best] > 0) {
        const int shown = hovered >= 0 && hovered < count ? hovered : best;
        const std::wstring label = (shown == best ? L"最忙 " : L"") + barName(shown) + L" · " + grouped(values[shown]) + L" 次";
        text(g, label, ChartLeft + ChartWidth, ChartTop - 34, 12, theme.subtext, theme.panel, false, Align::Right);
    } else {
        text(g, L"还没有分时记录", ChartLeft + ChartWidth * 0.5f, ChartTop + 34, 12, theme.subtext, theme.panel, false, Align::Center);
    }

    const float slot = ChartWidth / count;
    const float width = std::min(slot - 3.0f, 26.0f);
    for (int i = 0; i < count; ++i) {
        if (values[i] == 0) continue;
        const float height = std::max(3.0f, ChartHeight * values[i] / values[best]);
        const float x = ChartLeft + slot * i + (slot - width) * 0.5f;
        const float y = ChartTop + ChartHeight - height;
        const auto state = g.Save();
        g.SetClip(RectF(x, y, width, height), CombineModeIntersect); // round only the top corners
        rounded(g, x, y, width, height + 8, std::min(4.0f, width * 0.5f), theme.accent);
        g.Restore(state);
        if (i == hovered) rounded(g, x, ChartTop + ChartHeight + 2, width, 2, 1, theme.text);
    }
    Pen baseline(theme.line, 1.0f);
    g.DrawLine(&baseline, ChartLeft, ChartTop + ChartHeight + 0.5f, ChartLeft + ChartWidth, ChartTop + ChartHeight + 0.5f);
    constexpr const wchar_t* weekdays[] = {L"一", L"二", L"三", L"四", L"五", L"六", L"日"};
    for (int i = 0; i < count; ++i) {
        if (page == Page::Day && i % 6 != 0) continue;
        const std::wstring label = page == Page::Day ? std::to_wstring(i) : weekdays[i];
        text(g, label, ChartLeft + slot * (i + 0.5f), ChartTop + ChartHeight + 6, 10.5f, theme.subtext, theme.panel, false, Align::Center);
    }
}

inline void stat(Gdiplus::Graphics& g, const ui::Theme& theme, float x, const wchar_t* label, const std::wstring& value) {
    rounded(g, x, 222, 112, 56, 11, theme.raised);
    text(g, label, x + 12, 230, 11, theme.subtext, theme.raised);
    text(g, value, x + 12, 246, 18, theme.text, theme.raised, true);
}

inline void footer(Gdiplus::Graphics& g, const ui::Theme& theme) {
    text(g, L"SachiCat", 24, 474, 10.5f, theme.subtext, theme.panel, true);
    text(g, L"只统计次数，不记录按键内容", 376, 474, 10.5f, theme.subtext, theme.panel, false, Align::Right);
}

inline void report(Gdiplus::Graphics& g, const ui::Theme& theme, const Tracker& tracker, const CatSettings& settings, const CatPhysics& cat, Page page, int back, int hovered) {
    const bool daily = page == Page::Day;
    const int32_t first = daily ? tracker.today.serial - back : weekStart(tracker.today.serial) - 7 * back;
    const int days = daily ? 1 : 7;
    const Summary now = summarize(tracker, first, days);
    text(g, daily ? L"打字日报" : L"打字周报", 24, 20, 20, theme.text, theme.panel, true);
    text(g, daily ? dateText(first, true) : dateText(first, false) + L" – " + dateText(first + 6, false),
         376, 26, 12, theme.subtext, theme.panel, false, Align::Right);

    text(g, daily ? (back == 0 ? L"今天敲了" : L"这天敲了") : (back == 0 ? L"这周敲了" : L"上周敲了"), 24, 78, 13, theme.subtext, theme.panel);
    const std::wstring number = grouped(now.keys);
    text(g, number, 24, 96, number.size() > 7 ? 32.0f : 40.0f, theme.text, theme.panel, true);
    text(g, L"次键盘", 24, 151, 13, theme.subtext, theme.panel);
    // Compare with the period before it only when that period was recorded and is complete.
    const int32_t previous = first - days;
    const Summary before = summarize(tracker, previous, days);
    if (back > 0 && previous >= tracker.oldestDay() && before.keys > 0) {
        const int change = now.keys - before.keys;
        const std::wstring than = daily ? L"比前一天" : L"比前一周";
        text(g, change == 0 ? than + L"一样多" : than + (change > 0 ? L"多 " : L"少 ") + grouped(std::abs(change)), 24, 177, 12, theme.subtext, theme.panel);
    } else if (before.keys > 0) {
        text(g, (daily ? L"昨天 " : L"上周 ") + grouped(before.keys), 24, 177, 12, theme.subtext, theme.panel);
    }
    portrait(g, settings, cat, 196, 58, 180, 148);

    if (daily) stat(g, theme, 24, L"最高手速", grouped(now.peakKpm) + L" KPM");
    else stat(g, theme, 24, L"平均每天", grouped(now.activeDays ? now.keys / now.activeDays : 0));
    stat(g, theme, 144, L"摸猫", grouped(now.pets) + L" 次");
    stat(g, theme, 264, L"喂零食", grouped(now.treats) + L" 次");

    chart(g, theme, tracker, page, first, hovered);
    text(g, daily ? catRemark(now.keys) : catRemark(now.activeDays ? now.keys / now.activeDays : 0), 24, 446, 12.5f, theme.text, theme.panel);
    footer(g, theme);
}

inline void achievements(Gdiplus::Graphics& g, const ui::Theme& theme, const Tracker& tracker) {
    using namespace Gdiplus;
    text(g, L"好感与成就", 24, 20, 20, theme.text, theme.panel, true);
    text(g, L"已解锁 " + std::to_wstring(tracker.unlockedCount()) + L" / " + std::to_wstring(AchievementCount), 376, 26, 12, theme.subtext, theme.panel, false, Align::Right);
    const int level = tracker.level();
    text(g, levelTitle(tracker), 24, 60, 24, theme.text, theme.panel, true);
    const std::wstring next = level == LevelCount ? L"好感 " + grouped(tracker.affection())
        : L"还差 " + grouped(Levels[level].points - tracker.affection()) + L" 点到 Lv." + std::to_wstring(level + 1);
    text(g, next, 376, 71, 12, theme.subtext, theme.panel, false, Align::Right);
    rounded(g, 24, 100, 352, 8, 4, theme.line);
    rounded(g, 24, 100, std::max(8.0f, 352 * tracker.levelFraction()), 8, 4, theme.accent);
    text(g, L"打字、摸猫、喂零食都会涨好感，每天有上限。连续陪伴 " + std::to_wstring(tracker.currentStreak()) + L" 天。", 24, 118, 11.5f, theme.subtext, theme.panel);

    for (int i = 0; i < AchievementCount; ++i) {
        const Achievement& item = Achievements[i];
        const bool done = tracker.isUnlocked(i);
        const float x = i % 2 ? 204.0f : 24.0f, y = 146.0f + (i / 2) * 53.0f;
        rounded(g, x, y, 172, 47, 11, theme.raised);
        const auto state = g.Save();
        g.TranslateTransform(x + 24, y + 23.5f);
        SolidBrush badge(done ? theme.accent : theme.line);
        if (item.reward == Accessory::None) {
            g.FillEllipse(&badge, -15.0f, -15.0f, 30.0f, 30.0f);
            ProgressArt::paw(g, done ? theme.panel : theme.subtext);
        } else {
            SolidBrush plate(done ? theme.text : theme.line);
            g.FillEllipse(&plate, -15.0f, -15.0f, 30.0f, 30.0f);
            ProgressArt::icon(g, item.reward);
            SolidBrush veil(faded(theme.line, 0.62f));
            if (!done) g.FillEllipse(&veil, -16.0f, -16.0f, 32.0f, 32.0f);
        }
        g.Restore(state);
        text(g, item.title, x + 46, y + 7, 13, done ? theme.text : theme.subtext, theme.raised, true);
        std::wstring detail = item.rule;
        if (done && item.reward != Accessory::None) detail = std::wstring(L"已获得") + accessoryName(item.reward);
        text(g, detail, x + 46, y + 27, 10.5f, theme.subtext, theme.raised);
        if (!done) {
            const int percent = (int)std::min<int64_t>(99, tracker.progressToward(item) * 100 / item.target);
            text(g, std::to_wstring(percent) + L"%", x + 164, y + 9, 10.5f, theme.subtext, theme.raised, false, Align::Right);
        }
    }
    footer(g, theme);
}

inline void draw(Gdiplus::Graphics& g, const Tracker& tracker, const CatSettings& settings, const CatPhysics& cat, Page page, int back, int hovered = -1) {
    using namespace Gdiplus;
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    const ui::Theme& theme = ui::themeFor(cat.outfit);
    if (page == Page::Achievements) achievements(g, theme, tracker);
    else report(g, theme, tracker, settings, cat, page, back, hovered);
}

// MARK: - Notice above the cat

constexpr float NoticeSeconds = 5.5f;

inline void notice(Gdiplus::Graphics& g, const Notice& item, float age, const ui::Theme& theme) {
    using namespace Gdiplus;
    const float alpha = CatPhysics::ease(age / 0.25f) * CatPhysics::ease((NoticeSeconds - age) / 0.45f);
    if (alpha <= 0.01f) return;
    const auto width = [&](const std::wstring& value, float size, int style) {
        RectF box;
        g.MeasureString(value.c_str(), -1, &CatRenderer::cachedFont(L"Microsoft YaHei UI", size, style), PointF(0, 0),
                        StringFormat::GenericTypographic(), &box);
        return box.Width;
    };
    const float inner = std::max(width(item.title, 13, FontStyleBold), width(item.detail, 11, FontStyleRegular));
    const float w = std::min(inner + 56, 352.0f), x = CatPhysics::SeatAnchor.x - w * 0.5f;
    const float y = 6.0f - 6.0f * (1.0f - CatPhysics::ease(age / 0.25f));
    rounded(g, x, y, w, 44, 11, faded(theme.panel, 0.94f * alpha));
    const auto state = g.Save();
    g.TranslateTransform(x + 23, y + 22);
    if (alpha > 0.6f) ProgressArt::paw(g, theme.accent);
    g.Restore(state);
    floatingText(g, item.title, x + 42, y + 6, 13, faded(theme.text, alpha), true);
    floatingText(g, item.detail, x + 42, y + 24, 11, faded(theme.subtext, alpha));
}

} // namespace ReportCard
