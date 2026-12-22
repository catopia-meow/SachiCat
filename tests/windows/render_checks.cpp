// Windows renderer checks. Builds against the real headers in windows/src and draws into
// off-screen GDI+ bitmaps, so it never opens a window, reads input or changes settings.
// Build and run: tests/windows/run.bat (CI runs it on windows-latest).
#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <map>
#include <tuple>
#include <string>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <random>
#include <functional>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <cmath>
#include <algorithm>
#include <cwctype>
#include <cwchar>
#include <cstdint>
#include <cstring>
// The leg shading helper and bar layout are private to the renderer; open them up for this test
// only. Standard headers are included above so the macro never touches them.
#define _ALLOW_KEYWORD_MACROS
#define private public
#include "../../windows/src/CatRenderer.hpp"
#include "../../windows/src/Focus.hpp"
#include "../../windows/src/CatCursors.hpp"
#undef private
#include "../../windows/src/CatMenu.hpp"
#include "../../windows/src/ReportWindow.hpp"
#include "../../windows/src/Stats.hpp"

#pragma comment(lib, "gdiplus.lib")

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { std::printf("FAIL: %s\n", msg); ++failures; } } while (0)

struct Canvas {
    int w, h;
    std::vector<BYTE> pixels;
    Gdiplus::Bitmap bitmap;
    Canvas(int width, int height)
        : w(width), h(height), pixels((size_t)width * height * 4, 0),
          bitmap(width, height, width * 4, PixelFormat32bppPARGB, pixels.data()) {}
    const BYTE* at(int x, int y) const { return &pixels[((size_t)y * w + x) * 4]; } // B, G, R, A
};

#include "../focus/timer_checks.hpp"

static std::vector<BYTE> renderFrame(const CatPhysics& physics, const CatSettings& settings) {
    Canvas canvas(360, 320);
    {
        Gdiplus::Graphics g(&canvas.bitmap);
        g.Clear(Gdiplus::Color(0, 0, 0, 0));
        CatRenderer::draw(g, physics, settings, false);
    }
    return canvas.pixels;
}

static void orcaLegHasSoftSlantedEdge() {
    // One straight left foreleg (body centre to its right), shoulder at the top, paw at the bottom.
    Canvas canvas(40, 120);
    {
        Gdiplus::Graphics g(&canvas.bitmap);
        g.Clear(Gdiplus::Color(0, 0, 0, 0));
        Gdiplus::GraphicsPath leg;
        leg.AddRectangle(Gdiplus::RectF(12.5f, 10.0f, 15.0f, 100.0f));
        CatRenderer::fillOrcaForeleg(g, leg, {20.0f, 10.0f}, {20.0f, 110.0f}, 1.0f);
    }
    // First row in a column where the fur has turned black.
    auto blackFrom = [&](int x) {
        for (int y = 10; y < 110; ++y) {
            const BYTE* p = canvas.at(x, y);
            if (p[3] >= 250 && (p[0] + p[1] + p[2]) / 3 < 40) return y;
        }
        return 110;
    };
    int grey = 0, white = 0, black = 0;
    for (int y = 10; y < 110; ++y) {
        const BYTE* p = canvas.at(20, y);
        if (p[3] < 250) continue; // the transparent shoulder cap blends into the chest
        int luma = (p[0] + p[1] + p[2]) / 3;
        if (luma > 220) ++white;
        else if (luma < 40) ++black;
        else ++grey;
    }
    int outer = blackFrom(14), inner = blackFrom(26);
    std::printf("orca leg: %d white, %d grey, %d black rows; black from row %d outer, %d inner\n",
                white, grey, black, outer, inner);
    CHECK(white > 3 && black > 40, "Orca foreleg should show a white shoulder and a black leg");
    CHECK(grey >= 2, "Orca foreleg white-to-black edge should be slightly soft");
    CHECK(grey <= 10, "Orca foreleg white-to-black edge should stay short, not a long grey ramp");
    CHECK(inner - outer >= 6, "Orca foreleg edge should slant down toward the chest");
}

static void legendsOnlyOnGlowingKeys() {
    CatPhysics physics;
    CatSettings withLegends;
    withLegends.coatTheme = CatCoatTheme::ClassicBlack;
    withLegends.showKeyLegends = true;
    withLegends.autoDeskMode = false;
    CatSettings withoutLegends = withLegends;
    withoutLegends.showKeyLegends = false;
    CHECK(renderFrame(physics, withLegends) == renderFrame(physics, withoutLegends),
          "Idle keys should not draw legends");
    physics.keyGlow[PhysicalKey::W] = 1.0f;
    CHECK(renderFrame(physics, withLegends) != renderFrame(physics, withoutLegends),
          "A glowing key should show its legend");
}

static void controlBarLayout() {
    const PetControl expected[] = {PetControl::Treat, PetControl::Sleep, PetControl::Music,
                                   PetControl::Mode, PetControl::Hide};
    int i = 0;
    for (const auto& button : CatRenderer::controlButtons) {
        CHECK(i < 5 && button.control == expected[i], "Unexpected control bar button");
        Pt centre{button.x + button.width * 0.5f, CatRenderer::controlTop + CatRenderer::controlHeight * 0.5f};
        CHECK(CatRenderer::controlAt(centre) == button.control, "Button centre should hit its own button");
        CHECK(button.x >= CatRenderer::controlBarLeft && button.x + button.width <= CatRenderer::controlBarRight,
              "Button should sit inside the bar");
        ++i;
    }
    CHECK(i == 5, "Control bar should have five buttons");
    CatPhysics physics;
    CHECK(CatRenderer::resolveControl(PetControl::Sleep, physics) == PetControl::Sleep, "Awake cat shows sleep");
    physics.goToSleep();
    CHECK(CatRenderer::resolveControl(PetControl::Sleep, physics) == PetControl::Wake, "Sleeping cat shows wake");
    CHECK(CatRenderer::controlEnabled(CatRenderer::resolveControl(PetControl::Sleep, physics), physics),
          "Wake should be enabled while sleeping");
}

static void fontsAreCached() {
    const Gdiplus::Font& a = CatRenderer::cachedFont(L"Segoe UI", 11.0f, Gdiplus::FontStyleBold);
    const Gdiplus::Font& b = CatRenderer::cachedFont(L"Segoe UI", 11.01f, Gdiplus::FontStyleBold);
    const Gdiplus::Font& c = CatRenderer::cachedFont(L"Segoe UI", 9.2f, Gdiplus::FontStyleBold);
    CHECK(&a == &b, "Nearly equal sizes should share one cached font");
    CHECK(&a != &c, "Different sizes should get different fonts");
}

static void everyCoatDraws() {
    for (int coat = 0; coat <= (int)CatCoatTheme::DopeyCat; ++coat) {
        if ((CatCoatTheme)coat == CatCoatTheme::DopeyCat) continue; // needs the embedded art resource
        CatPhysics physics;
        CatSettings settings;
        settings.coatTheme = (CatCoatTheme)coat;
        settings.showControls = true;
        auto pixels = renderFrame(physics, settings);
        size_t painted = 0;
        for (size_t i = 3; i < pixels.size(); i += 4) painted += pixels[i] != 0;
        CHECK(painted > 10000, "Every coat should render a visible cat");
    }
}

static void eggTrailFollowsAndFades() {
    CatPhysics physics;
    physics.resetEggTrail();
    for (int i = 0; i < 6; ++i) {
        physics.rollEgg(30.0f, 0.0f);
        physics.coastEgg(1.0f / 60.0f);
    }
    CHECK(!physics.eggTrail.empty(), "Rolling the egg should leave a trail");
    bool behind = true;
    for (const auto& s : physics.eggTrail) behind = behind && s.travel.x <= physics.eggTravel.x;
    CHECK(behind, "The egg trail should stay behind the direction of travel");
    CHECK(physics.eggTrail.size() <= CatPhysics::EggTrailMax, "The egg trail should stay bounded");
    for (int i = 0; i < 30; ++i) physics.coastEgg(1.0f / 60.0f);
    CHECK(physics.eggTrail.empty(), "The egg trail should fade out once the drag stops moving");
}

static void focusCompanionDrawsAndRests() {
    using namespace focus;
    const auto painted = [](const Companion& companion, double now, float scale = 1.0f) {
        Canvas canvas((int)(360 * scale), (int)(320 * scale));
        {
            Gdiplus::Graphics g(&canvas.bitmap);
            g.Clear(Gdiplus::Color(0, 0, 0, 0));
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.ScaleTransform(scale, scale);
            companion.draw(g, now, ui::everyday());
        }
        bool inside = true;
        size_t count = 0;
        for (int y = 0; y < canvas.h; ++y) for (int x = 0; x < canvas.w; ++x) {
            if (!canvas.at(x, y)[3]) continue;
            ++count;
            if (x == 0 || y == 0 || x == canvas.w - 1 || y > 26 + 46 * scale) inside = false;
        }
        if (!inside) std::printf("At %.0f%% of the full size:\n", scale * 100.0f);
        CHECK(inside, "Focus overlay should stay above the cat and inside the canvas");
        return count;
    };
    Companion companion;
    CatPhysics physics;
    CHECK(painted(companion, 100.0) == 0, "Nothing should be drawn without a session");
    companion.timer.start(companion.settings, 100.0);
    const size_t countdown = painted(companion, 100.0);
    CHECK(countdown > 500, "A running session should show the countdown");
    companion.settings.showTimer = false;
    CHECK(painted(companion, 100.0) == 0, "The countdown can be hidden");
    companion.say(100.0, L"专注完成，休息 15 分钟", L"动动键盘或鼠标，就开始下一轮", 10.0, false);
    CHECK(painted(companion, 105.0) > countdown, "The bubble should show");
    CHECK(painted(companion, 105.0, 0.5f) > painted(companion, 105.0) * 55 / 100, "The bubble should stay readable next to a small cat");
    // Letters are rounded to whole pixels, so every size of the cat gives the bubble another width.
    for (int percent = 50; percent < 100; percent += 2) {
        painted(companion, 105.0, percent / 100.0f);
        painted(companion, 111.0, percent / 100.0f);
    }
    CHECK(painted(companion, 111.0) == 0, "The bubble should go away by itself");

    HMENU menu = CreatePopupMenu();
    companion.appendTile(menu);
    companion.appendMenu(menu);
    catmenu::Panel panel;
    panel.load(GetSubMenu(menu, 1), false, ui::themeFor(season::Outfit::None));
    int segments = 0, lines = 0, chosen = 0;
    float previousTop = -1.0f;
    for (const auto& item : panel.items) {
        CHECK(!item.sub, "The styled menu has one level of submenus");
        if (item.kind != catmenu::Kind::Segment) continue;
        ++segments;
        chosen += item.checked;
        if (item.box.Y != previousTop) ++lines;
        previousTop = item.box.Y;
    }
    CHECK(segments == 13 && lines == 3 && chosen == 3, "Lengths and both reminders should each fill one segmented line");
    DestroyMenu(menu);

    physics.quietCompanion = true;
    InputEngine engine;
    CHECK(!physics.breakDue(1.0f, engine, nowSeconds() + 7200.0, false), "The cat should not nap during a focus session");
    physics.quietCompanion = false;
    CHECK(physics.breakDue(1.0f, engine, nowSeconds() + 7200.0, false), "The usual idle nap should still work");
}

static void santaHatFollowsTheCalendar() {
    CHECK(!season::isChristmas(11, 30) && season::isChristmas(12, 1), "Christmas should start on December 1");
    CHECK(season::isChristmas(12, 26) && !season::isChristmas(12, 27), "Christmas should end after December 26");
    CHECK(season::outfitFor(2026, 12, 24) == season::Outfit::SantaHat, "Christmas Eve should bring the hat");
    CHECK(season::outfitFor(2026, 6, 24) == season::Outfit::None, "Ordinary days should have no outfit");

    auto redPixels = [](const CatPhysics& physics, const CatSettings& settings) {
        const auto pixels = renderFrame(physics, settings);
        int red = 0;
        for (size_t i = 0; i < pixels.size(); i += 4)
            red += pixels[i + 2] > 150 && pixels[i + 1] < 90 && pixels[i] < 90 && pixels[i + 3] == 255;
        return red;
    };
    for (int coat = 0; coat < (int)CatCoatTheme::DopeyCat; ++coat) {
        CatPhysics physics;
        CatSettings settings;
        settings.coatTheme = (CatCoatTheme)coat;
        CHECK(redPixels(physics, settings) < 20, "No outfit should mean no hat");
        physics.outfit = season::Outfit::SantaHat;
        CHECK(redPixels(physics, settings) > 400, "Every coat should wear the Santa hat");
        physics.outfit = season::Outfit::RedScarf;
        CHECK(redPixels(physics, settings) > 400, "Every coat should wear the red scarf");
    }
}

static void interfaceDressesUpWithTheCat() {
    CHECK(ui::themeFor(season::outfitFor(2026, 12, 26)).christmas, "The Christmas look should last through December 26");
    CHECK(!ui::themeFor(season::outfitFor(2026, 12, 27)).christmas, "The everyday look should return on December 27");

    CatSettings settings;
    CatPhysics everyday, christmas;
    christmas.outfit = season::Outfit::SantaHat;
    const auto bar = [&](const CatPhysics& physics) {
        Canvas canvas(360, 342);
        Gdiplus::Graphics g(&canvas.bitmap);
        CatRenderer::drawControls(g, physics, settings);
        const BYTE* panel = canvas.at((int)CatRenderer::controlBarLeft + 2, 325);
        return std::vector<int>{panel[2], panel[1], panel[0]};
    };
    CHECK((bar(everyday) == std::vector<int>{0x18, 0x18, 0x1B}), "The everyday icon bar should be ink black");
    CHECK((bar(christmas) == std::vector<int>{0x14, 0x35, 0x2B}), "The Christmas icon bar should be pine green");
}

static void menuPanelsShowEveryLine() {
    using catmenu::Kind;
    HMENU menu = CreatePopupMenu(), sub = CreatePopupMenu();
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr); // a separator at the edge is dropped
    for (UINT id = 1; id <= 3; ++id) catmenu::add(menu, Kind::Tile, id, L"tile", 0, (unsigned)PetControl::Treat);
    catmenu::add(menu, Kind::Toggle, 4, L"toggle", MF_CHECKED);
    AppendMenuW(menu, MF_STRING, 5, L"plain\tvalue"); // lines added without a kind still show up
    AppendMenuW(menu, MF_STRING | MF_GRAYED, 6, L"grey");
    AppendMenuW(sub, MF_STRING, 7, L"inside");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)sub, L"more");
    for (const ui::Theme* theme : {&ui::everyday(), &ui::christmas()}) {
        catmenu::Panel panel;
        panel.load(menu, true, *theme);
        CHECK(panel.items.size() == 7, "Every menu line should be kept");
        if (panel.items.size() != 7) break;
        CHECK(panel.items[0].box.Y == panel.items[2].box.Y, "Tiles should share a line");
        CHECK(panel.items[4].kind == Kind::Row && panel.items[4].value == L"value", "Plain items should become rows");
        CHECK(!panel.items[5].clickable() && panel.items[6].sub == sub, "Grey lines and submenus should be recognised");
        for (size_t i = 0; i < panel.items.size(); ++i) {
            const Gdiplus::RectF& b = panel.items[i].box;
            CHECK(b.X >= 0 && b.Y >= 0 && b.X + b.Width <= panel.width && b.Y + b.Height <= panel.height, "Lines should stay inside the panel");
            const int hit = panel.hit(b.X + b.Width / 2, b.Y + b.Height / 2);
            CHECK(hit == (panel.items[i].clickable() ? (int)i : -1), "A line should be found under its own centre");
        }
        Canvas canvas(360, 420);
        Gdiplus::Graphics g(&canvas.bitmap);
        catmenu::Popup::prepare(g, 1.0f, catmenu::Panel::Margin);
        panel.draw(g, *theme, 3, -1, -1);
        CHECK(canvas.at(180, 30)[3] == 255, "The menu panel should be opaque");
    }
    DestroyMenu(menu);
}

static void interfaceTextIsSharp() {
    for (const float offset : {0.0f, 0.5f}) {
        Canvas canvas(60, 40);
        Gdiplus::Graphics g(&canvas.bitmap);
        catmenu::Popup::prepare(g, 1.0f, 4.0f);
        g.Clear(Gdiplus::Color(255, 0, 0, 0));
        ui::Text(g, 14.0f).draw(L"\u4E09", Gdiplus::Color(255, 255, 255, 255), Gdiplus::Color(255, 0, 0, 0), {4.0f, 2.0f + offset, 40.0f, 30.0f});
        int strokes = 0, smeared = 0;
        for (int y = 0; y < canvas.h; ++y) {
            BYTE brightest = 0;
            for (int x = 0; x < canvas.w; ++x) brightest = std::max(brightest, canvas.at(x, y)[1]);
            strokes += brightest > 190;
            smeared += brightest > 50 && brightest <= 190;
        }
        CHECK(strokes >= 3 && smeared == 0, "Horizontal strokes of interface text should fill whole pixel rows");
        CHECK(canvas.at(10, 15)[3] == 255, "Interface text should leave the panel opaque");
    }
}

static void newYearDates() {
    using season::isNewYear;
    CHECK(!isNewYear(2026, 12, 30) && isNewYear(2026, 12, 31), "The scarf should come out on December 31");
    CHECK(isNewYear(2027, 1, 3) && !isNewYear(2027, 1, 4), "The scarf should go away after January 3");
    CHECK(!isNewYear(2027, 2, 4) && isNewYear(2027, 2, 5), "The scarf should return on Chinese New Year's Eve");
    CHECK(isNewYear(2027, 2, 20) && !isNewYear(2027, 2, 21), "The scarf should stay through the Lantern Festival");
    CHECK(isNewYear(2028, 2, 9) && !isNewYear(2028, 2, 10), "The Lantern Festival may fall in the next month");
    CHECK(season::isLateNight(23) && season::isLateNight(4) && !season::isLateNight(5) && !season::isLateNight(22),
          "Late night should run from 11 pm to 5 am");
}

static void clothesSwingWithTheCat() {
    const float dt = 1.0f / 60.0f;
    for (auto outfit : {season::Outfit::SantaHat, season::Outfit::RedScarf}) {
        CatPhysics physics;
        CatSettings settings;
        settings.autoDeskMode = false;
        physics.quietCompanion = true;
        physics.outfit = outfit;
        InputEngine engine;
        RECT window{0, 0, 360, 320};
        for (int i = 0; i < 180; ++i) physics.step(dt, window, engine, settings);
        CHECK(std::abs(physics.dangle().offset().x) < 1.0f, "Clothes should hang still on a still cat");
        for (int i = 0; i < 20; ++i) {
            OffsetRect(&window, 25, 0);
            physics.step(dt, window, engine, settings);
        }
        CHECK(physics.dangle().offset().x < -12.0f, "Clothes should trail behind a dragged cat");
        float furthest = 0.0f;
        for (int i = 0; i < 60; ++i) {
            physics.step(dt, window, engine, settings);
            furthest = std::max(furthest, physics.dangle().offset().x);
        }
        CHECK(furthest > 6.0f && furthest < 22.0f, "Clothes should swing past their rest when the cat stops");
        for (int i = 0; i < 180; ++i) physics.step(dt, window, engine, settings);
        CHECK(std::abs(physics.dangle().offset().x) < 1.0f, "Clothes should settle again");
    }
}

static void idleMotionsTakeTurns() {
    const float dt = 1.0f / 60.0f;
    double now = 0.0;
    IdleMotions motions;
    int started = 0;
    IdleMotion last = IdleMotion::None;
    for (int i = 0; i < 60 * 60; ++i, now += dt) {
        const IdleMotion before = motions.current();
        motions.step(dt, now, true, true, false, true, true, false, 0.4f, 0.5f);
        if (before == IdleMotion::None && motions.current() != IdleMotion::None) {
            CHECK(motions.current() != last, "The same idle motion should not play twice in a row");
            last = motions.current();
            ++started;
        }
    }
    CHECK(started >= 4 && started <= 8, "A minute alone should bring a handful of idle motions");

    IdleMotions busy;
    for (int i = 0; i < 60 * 60; ++i) busy.step(dt, 0.0, true, false, false, true, true, false, 0.4f, 0.5f);
    CHECK(busy.current() == IdleMotion::None, "No idle motion should start while the cat is not idle");

    IdleMotions random, requested;
    random.start(IdleMotion::Groom, 0.0);
    requested.start(IdleMotion::Stretch, 0.0, true);
    for (int i = 0; i < 30; ++i) {
        random.step(dt, 0.0, true, false, true, true, true, false, 0.4f, 0.5f);
        requested.step(dt, 0.0, true, false, true, true, true, false, 0.4f, 0.5f);
    }
    CHECK(random.current() == IdleMotion::None, "Input should end a random motion within half a second");
    CHECK(requested.current() == IdleMotion::Stretch, "A requested stretch should play on through input");
}

static void stretchRaisesBothPaws() {
    CatPhysics physics;
    CatSettings settings;
    settings.autoDeskMode = false;
    InputEngine engine;
    const RECT window{0, 0, 360, 320};
    CHECK(physics.startStretch(), "An awake cat at the desk should stretch");
    physics.quietCompanion = true;
    for (int i = 0; i < 100; ++i) physics.step(1.0f / 60.0f, window, engine, settings);
    CHECK(physics.leftPaw.point().y < 110.0f && physics.rightPaw.point().y < 110.0f, "A stretch should raise both paws");
    CHECK(physics.effectiveEyeClosure() > 0.9f, "A stretching cat should close its eyes");
    for (int i = 0; i < 200; ++i) physics.step(1.0f / 60.0f, window, engine, settings);
    CHECK(physics.leftPaw.point().y > 200.0f && physics.rightPaw.point().y > 200.0f, "The paws should come back down");
    physics.goToSleep();
    CHECK(!physics.startStretch(), "A sleeping cat should not stretch");
}

static void typeKeys(progress::Tracker& tracker, int32_t day, int hour, int count, double& clock, double gap = 0.5) {
    for (int i = 0; i < count; ++i) tracker.addKey(day, hour, clock += gap);
}

// Keep in step with tests/progress/main.swift.
static void progressRules() {
    using namespace progress;
    CHECK(serialFromDate(1970, 1, 1) == 0 && serialFromDate(2026, 12, 22) == 20809, "Day numbers should count from 1970");
    const Date leap = dateFromSerial(serialFromDate(2028, 2, 29));
    CHECK(leap.year == 2028 && leap.month == 2 && leap.day == 29, "Day numbers should convert back to dates");
    CHECK(weekday(20809) == 1 && weekStart(20809) == 20808, "December 22, 2026 is a Tuesday");
    CHECK(grouped(0) == L"0" && grouped(999) == L"999" && grouped(1234567) == L"1,234,567", "Counts should be grouped by thousands");

    double clock = 0;
    Tracker tracker;
    tracker.beginDay(20800);
    CHECK(tracker.affection() == 0 && tracker.level() == 1 && tracker.currentStreak() == 0, "A new cat starts at level 1");
    typeKeys(tracker, 20800, 9, 1000, clock);
    CHECK(tracker.affection() == 20 && tracker.today.hours[9] == 1000, "1,000 keys earn 10 points on top of the daily 10");
    CHECK(tracker.today.peakKpm == 126, "Two keys per second is 21 keys in a ten second window");
    tracker.addPets(20800, 1000);
    for (int i = 0; i < 100; ++i) tracker.addTreat(20800);
    CHECK(tracker.affection() == 75, "Pets and treats are capped each day");
    tracker.update();
    CHECK(tracker.isUnlocked(0) && tracker.owns(Accessory::EarBow) && tracker.owns(Accessory::FishClip), "Reached goals unlock");
    CHECK(!tracker.owns(Accessory::Crown) && !tracker.owns(Accessory::Bell), "Unreached goals stay locked");
    const size_t notices = tracker.notices.size();
    tracker.update();
    CHECK(tracker.notices.size() == notices, "Each unlock is announced once");

    for (int day = 20801; day <= 20806; ++day) typeKeys(tracker, day, 10, 10, clock);
    CHECK(tracker.currentStreak() == 7 && tracker.affection() == 75 + 6 * 10, "Seven days in a row make a streak");
    tracker.beginDay(20807);
    CHECK(tracker.currentStreak() == 7, "Today does not break the streak before it is over");
    tracker.beginDay(20806);
    CHECK(tracker.today.serial == 20807, "Stepping back over midnight stays on the later day");
    tracker.beginDay(20808);
    CHECK(tracker.currentStreak() == 0, "A missed day ends the streak");
    typeKeys(tracker, 20808, 10, 1, clock);
    CHECK(tracker.currentStreak() == 1, "The next active day starts a new streak");
    tracker.beginDay(20808 + 40);
    CHECK(tracker.history.empty(), "Days older than two weeks are forgotten");
    CHECK(tracker.totalKeys == 1061 && tracker.totalPets == 1000, "Totals outlive the daily counts");

    Tracker upgraded;
    upgraded.beginDay(20809);
    upgraded.adoptEarlierCounts(500, 60);
    CHECK(upgraded.today.keys == 500 && upgraded.totalPets == 60 && upgraded.affection() == 75, "Upgrading keeps earlier counts");
}

// With a folder argument the checks also save what they drew, for a person to look at.
static std::wstring previewFolder;
static void saveCanvas(Canvas& canvas, const wchar_t* name) {
    if (previewFolder.empty()) return;
    const CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
    CHECK(canvas.bitmap.Save((previewFolder + L"\\" + name).c_str(), &png, nullptr) == Gdiplus::Ok, "Preview should save");
}

static void accessoriesShowOnTheCat() {
    CatSettings settings;
    CatPhysics physics;
    const auto plain = renderFrame(physics, settings);
    for (int i = 1; i < progress::AccessoryCount; ++i) {
        const auto item = (progress::Accessory)i;
        const bool onNeck = item == progress::Accessory::Bell || item == progress::Accessory::BowTie;
        physics.outfit = season::Outfit::None;
        physics.accessory = item;
        CHECK(renderFrame(physics, settings) != plain, "Every accessory should be visible");
        physics.outfit = season::Outfit::SantaHat;
        physics.accessory = progress::Accessory::None;
        const auto hatOnly = renderFrame(physics, settings);
        physics.accessory = item;
        CHECK((renderFrame(physics, settings) != hatOnly) == onNeck, "The holiday hat replaces head accessories only");
    }
    Canvas sheet(6 * 360, 320);
    {
        Gdiplus::Graphics g(&sheet.bitmap);
        g.Clear(Gdiplus::Color(255, 190, 196, 190));
        physics.outfit = season::Outfit::None;
        for (int i = 1; i < progress::AccessoryCount; ++i) {
            physics.accessory = (progress::Accessory)i;
            const auto state = g.Save();
            g.TranslateTransform((i - 1) * 360.0f, 0);
            CatRenderer::draw(g, physics, settings);
            g.Restore(state);
        }
    }
    saveCanvas(sheet, L"accessories.png");
}

static void reportCardsDraw() {
    using namespace progress;
    constexpr int keysPerDay[] = {4200, 6100, 0, 8300, 7100, 900, 0, 5200, 9120};
    Tracker tracker;
    double clock = 0;
    for (int day = 0; day < 9; ++day) {
        const int32_t serial = 20801 + day;
        tracker.beginDay(serial);
        for (int i = 0; i < keysPerDay[day]; ++i) tracker.addKey(serial, 9 + i * i % 13, clock += 0.2);
        if (keysPerDay[day]) tracker.addPets(serial, 7);
        if (keysPerDay[day]) tracker.addTreat(serial);
        tracker.update();
    }
    CatSettings settings;
    CatPhysics cat;
    cat.accessory = Accessory::Bell;
    ReportWindow window;
    constexpr const wchar_t* names[] = {L"report-day.png", L"report-week.png", L"achievements.png"};
    for (int page = 0; page < 3; ++page) {
        Canvas canvas((int)ReportWindow::Width * 2, (int)ReportWindow::Height * 2);
        {
            Gdiplus::Graphics g(&canvas.bitmap);
            g.ScaleTransform(2, 2);
            window.preview({&tracker, &settings, &cat}, (ReportCard::Page)page);
            window.paint(g);
        }
        size_t accent = 0;
        for (size_t i = 0; i < canvas.pixels.size(); i += 4)
            accent += canvas.pixels[i] == 0x40 && canvas.pixels[i + 1] == 0xF4 && canvas.pixels[i + 2] == 0xC8;
        CHECK(accent > 2000, "Every page should draw its chart or level bar");
        saveCanvas(canvas, names[page]);
    }
    {
        cat.outfit = season::Outfit::SantaHat;
        Canvas canvas((int)ReportWindow::Width * 2, (int)ReportWindow::Height * 2);
        {
            Gdiplus::Graphics g(&canvas.bitmap);
            g.ScaleTransform(2, 2);
            window.preview({&tracker, &settings, &cat}, ReportCard::Page::Day);
            window.paint(g);
        }
        const BYTE* panel = canvas.at(440, 120);
        CHECK(panel[2] == 0x14 && panel[1] == 0x35 && panel[0] == 0x2B, "The card should be pine green at Christmas");
        saveCanvas(canvas, L"report-christmas.png");
        cat.outfit = season::Outfit::None;
    }
    CHECK(ReportCard::barAt(ReportCard::Page::Day, ReportCard::ChartLeft + 1, ReportCard::ChartTop + 5) == 0 &&
          ReportCard::barAt(ReportCard::Page::Week, ReportCard::ChartLeft + ReportCard::ChartWidth - 1, ReportCard::ChartTop + 5) == 6 &&
          ReportCard::barAt(ReportCard::Page::Achievements, 100, ReportCard::ChartTop + 5) == -1, "Bars should be found under the pointer");

    Canvas canvas(360, 320);
    {
        Gdiplus::Graphics g(&canvas.bitmap);
        g.Clear(Gdiplus::Color(255, 190, 196, 190));
        CatRenderer::draw(g, cat, settings);
        ReportCard::notice(g, tracker.notices.front(), 1.0f, ui::everyday());
    }
    saveCanvas(canvas, L"notice.png");
}

static void catPointersAreComplete() {
    using namespace cursorart;
    CHECK(!CatSettings().catCursors, "cat pointers are off until the user turns them on");
    for (int coat = 0; coat <= (int)CatCoatTheme::DopeyCat; ++coat) {
        std::vector<std::vector<DWORD>> seen;
        for (int i = 0; i < ShapeCount; ++i) {
            const Shape shape = (Shape)i;
            for (int size : {32, 48, 128}) {
                const auto pixels = render(shape, (CatCoatTheme)coat, EyeColorTheme::SoftAmber, size);
                const POINT hot = catcursors::hotspotPixels(shape, size);
                bool solidNearHotspot = false;
                const int reach = std::max(1, size / 16); // the cross has a gap right around its centre
                for (int y = -reach; y <= reach; ++y) for (int x = -reach; x <= reach; ++x) {
                    const int px = (int)hot.x + x, py = (int)hot.y + y;
                    if (px >= 0 && py >= 0 && px < size && py < size) solidNearHotspot |= (pixels[(size_t)py * size + px] >> 24) > 200;
                }
                CHECK(solidNearHotspot, "every pointer is drawn at the point where it clicks");
                bool cut = false;
                for (int k = 0; k < size; ++k)
                    for (DWORD v : {pixels[k], pixels[(size_t)(size - 1) * size + k], pixels[(size_t)k * size], pixels[(size_t)k * size + size - 1]})
                        cut |= (v >> 24) > 250;
                CHECK(!cut || shape == Shape::Hand, "no pointer is cut off at the edge of its picture");
                if (size == 32) seen.push_back(pixels);
            }
            const HCURSOR pointer = catcursors::create(shape, (CatCoatTheme)coat, EyeColorTheme::SoftAmber, 48);
            CHECK(pointer != nullptr, "Windows accepts every pointer, moving ones included");
            ICONINFO info{};
            if (pointer && GetIconInfo(pointer, &info)) {
                const POINT hot = catcursors::hotspotPixels(shape, 48);
                CHECK(!info.fIcon && (LONG)info.xHotspot == hot.x && (LONG)info.yHotspot == hot.y, "the click point survives the conversion");
                DeleteObject(info.hbmMask);
                if (info.hbmColor) DeleteObject(info.hbmColor);
            }
            if (pointer) DestroyCursor(pointer);
        }
        for (size_t a = 0; a < seen.size(); ++a) for (size_t b = a + 1; b < seen.size(); ++b)
            CHECK(seen[a] != seen[b], "all pointers of one cat look different");
    }
    CHECK(render(Shape::Wait, CatCoatTheme::OrcaCat, EyeColorTheme::SoftAmber, 32, 0) !=
          render(Shape::Wait, CatCoatTheme::OrcaCat, EyeColorTheme::SoftAmber, 32, 4), "the busy pointer moves");
}

int wmain(int argc, wchar_t** argv) {
    if (argc > 1) previewFolder = argv[1];
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) {
        std::printf("FAIL: GDI+ did not start\n");
        return 1;
    }
    orcaLegHasSoftSlantedEdge();
    legendsOnlyOnGlowingKeys();
    controlBarLayout();
    fontsAreCached();
    everyCoatDraws();
    eggTrailFollowsAndFades();
    focusTimerChecks();
    focusCompanionDrawsAndRests();
    santaHatFollowsTheCalendar();
    progressRules();
    accessoriesShowOnTheCat();
    reportCardsDraw();
    newYearDates();
    clothesSwingWithTheCat();
    idleMotionsTakeTurns();
    stretchRaisesBothPaws();
    interfaceDressesUpWithTheCat();
    menuPanelsShowEveryLine();
    catPointersAreComplete();
    interfaceTextIsSharp();
    // Cached fonts are intentionally never freed, so shutting GDI+ down here is safe.
    Gdiplus::GdiplusShutdown(token);
    if (failures) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("PASS: Windows renderer checks\n");
    return 0;
}
