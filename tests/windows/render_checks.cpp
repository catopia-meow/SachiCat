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
#undef private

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
    const auto painted = [](const Companion& companion, double now) {
        Canvas canvas(360, 320);
        {
            Gdiplus::Graphics g(&canvas.bitmap);
            g.Clear(Gdiplus::Color(0, 0, 0, 0));
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            companion.draw(g, now);
        }
        bool inside = true;
        size_t count = 0;
        for (int y = 0; y < canvas.h; ++y) for (int x = 0; x < canvas.w; ++x) {
            if (!canvas.at(x, y)[3]) continue;
            ++count;
            if (x == 0 || y == 0 || x == canvas.w - 1 || y > 60) inside = false;
        }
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
    CHECK(painted(companion, 111.0) == 0, "The bubble should go away by itself");

    physics.quietCompanion = true;
    InputEngine engine;
    CHECK(!physics.breakDue(1.0f, engine, nowSeconds() + 7200.0, false), "The cat should not nap during a focus session");
    physics.quietCompanion = false;
    CHECK(physics.breakDue(1.0f, engine, nowSeconds() + 7200.0, false), "The usual idle nap should still work");
}

static void shots() {
    CreateDirectoryW(L"shots", nullptr);
    CLSID png; CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png);
    int n = 0;
    for (int state = 0; state < 5; ++state) for (int coat : {4, 0}) {
        Canvas canvas(720, 640);
        CatPhysics physics; CatSettings settings; settings.coatTheme = (CatCoatTheme)coat;
        focus::Companion c;
        double now = 100;
        if (state) c.timer.start(c.settings, now);
        if (state == 1) c.say(now, L"开始专注", L"我在这儿陪你", 10, false);
        if (state >= 3) { c.timer.tick(c.settings, now, 0); for (int i = 0; i < 1560; ++i) { now += 1; c.timer.tick(c.settings, now, 0); } }
        if (state == 3) c.say(now, L"休息结束", L"动动键盘或鼠标，就开始下一轮", 10, false);
        if (state == 4) physics.goToSleep(), physics.sleepiness = 1;
        { Gdiplus::Graphics g(&canvas.bitmap); g.Clear(Gdiplus::Color(255, 120, 150, 180)); g.ScaleTransform(2, 2);
          CatRenderer::draw(g, physics, settings); c.draw(g, now + 1); }
        wchar_t name[64]; swprintf(name, 64, L"shots\\win-%d-%d.png", state, coat);
        canvas.bitmap.Save(name, &png);
    }
}

int main() {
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
    shots();
    // Cached fonts are intentionally never freed, so shutting GDI+ down here is safe.
    Gdiplus::GdiplusShutdown(token);
    if (failures) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("PASS: Windows renderer checks\n");
    return 0;
}
