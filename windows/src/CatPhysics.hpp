#pragma once
#define NOMINMAX
#include <windows.h>
#include <cmath>
#include <vector>
#include <deque>
#include <unordered_map>
#include <random>
#include <algorithm>
#include "KeyMap.hpp"
#include "InputEngine.hpp"
#include "Season.hpp"
#include "Progress.hpp"
#include "IdleMotion.hpp"

enum class CatCoatTheme : int {
    ClassicBlack = 0,
    Siamese = 1,
    Shorthair = 2,
    OrangeWhite = 3,
    OrcaCat = 4,
    DopeyCat = 5
};

enum class KeyboardTheme : int {
    ClassicMilk = 0,
    MidnightHacker = 1,
    RetroCream = 2,
    DopeyBlue = 3
};

enum class EyeColorTheme : int {
    NeonChartreuse = 0,
    SiameseBlue = 1,
    WarmAmber = 2,
    IceCyan = 3,
    SoftAmber = 4,
    ReferenceHazel = 5
};

enum class DeskMode { Keyboard, Tablet, Auto, Arcade };

struct CatSettings {
    bool tabletMode = false;
    bool autoDeskMode = true;
    bool arcadeMode = false;
    bool showKeyBadges = true;
    bool showMouseBadges = false;
    bool showControls = false;
    bool greenScreenCapture = false;
    bool liveCapture = false; // the extra window for streaming software, see CaptureWindow.hpp
    bool doubleClickWake = true;
    bool showKeyLegends = true;
    bool footEasterEgg = true;
    bool petInteraction = true;
    bool holidayOutfits = true;
    bool catCursors = false; // Windows only: cat mouse pointers in the colours of the chosen coat
    progress::Accessory accessory = progress::Accessory::None; // the chosen reward
    bool fullClickThrough = false;
    bool alwaysOnTop = true;
    bool runAsAdmin = false; // relaunch elevated so keys typed into admin-level games are visible (UIPI)
    float scale = 1.0f;
    CatCoatTheme coatTheme = CatCoatTheme::OrcaCat;
    KeyboardTheme keyboardTheme = KeyboardTheme::ClassicMilk;
    KeyboardTheme dopeyKeyboardTheme = KeyboardTheme::DopeyBlue;
    KeyboardTheme activeKeyboardTheme() const {
        return coatTheme == CatCoatTheme::DopeyCat ? dopeyKeyboardTheme : keyboardTheme;
    }
    void setActiveKeyboardTheme(KeyboardTheme theme) {
        (coatTheme == CatCoatTheme::DopeyCat ? dopeyKeyboardTheme : keyboardTheme) = theme;
    }
    EyeColorTheme eyeTheme = EyeColorTheme::ReferenceHazel;
    int posX = -99999;
    int posY = -99999;

    DeskMode deskMode() const {
        return arcadeMode ? DeskMode::Arcade : (autoDeskMode ? DeskMode::Auto : (tabletMode ? DeskMode::Tablet : DeskMode::Keyboard));
    }

    // Settings live under HKCU\Software\KuroCat, the app's former name. Keep the key so existing
    // users keep their settings after upgrading.
    void loadFromRegistry() {
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\KuroCat", 0, KEY_READ, &hKey) != ERROR_SUCCESS) return;
        auto readDword = [&](const wchar_t* name, DWORD defVal) -> DWORD {
            DWORD val = defVal, sz = sizeof(val);
            if (RegQueryValueExW(hKey, name, nullptr, nullptr, (LPBYTE)&val, &sz) == ERROR_SUCCESS) return val;
            return defVal;
        };
        autoDeskMode     = readDword(L"AutoDeskMode", autoDeskMode) != 0;
        tabletMode       = readDword(L"TabletMode", tabletMode) != 0;
        arcadeMode       = readDword(L"ArcadeMode", arcadeMode) != 0;
        if (arcadeMode) autoDeskMode = tabletMode = false;
        showKeyBadges    = readDword(L"ShowKeyBadges", showKeyBadges) != 0;
        showMouseBadges  = readDword(L"ShowMouseBadges", showMouseBadges) != 0;
        showControls     = readDword(L"ControlsVisible", showControls) != 0;
        greenScreenCapture = readDword(L"GreenScreenCapture", greenScreenCapture) != 0;
        // Up to 2.10 the green screen had no switch of its own: whoever uses it is streaming.
        liveCapture      = readDword(L"LiveCapture", greenScreenCapture) != 0;
        doubleClickWake  = readDword(L"DoubleClickWake", doubleClickWake) != 0;
        showKeyLegends   = readDword(L"ShowKeyLegends", showKeyLegends) != 0;
        footEasterEgg    = readDword(L"FootEasterEgg", footEasterEgg) != 0;
        petInteraction   = readDword(L"PetInteraction", petInteraction) != 0;
        holidayOutfits   = readDword(L"HolidayOutfits", holidayOutfits) != 0;
        catCursors       = readDword(L"CatCursors", catCursors) != 0;
        accessory        = (progress::Accessory)std::clamp((int)readDword(L"Accessory", (DWORD)accessory), 0, progress::AccessoryCount - 1);
        fullClickThrough = readDword(L"FullClickThrough", fullClickThrough) != 0;
        alwaysOnTop      = readDword(L"AlwaysOnTop", alwaysOnTop) != 0;
        runAsAdmin       = readDword(L"RunAsAdmin", runAsAdmin) != 0;
        scale            = std::clamp((float)readDword(L"ScalePct", (DWORD)(scale * 100.0f)) / 100.0f, 0.5f, 2.0f);
        coatTheme        = (CatCoatTheme)std::clamp((int)readDword(L"CoatTheme", (DWORD)coatTheme), 0, (int)CatCoatTheme::DopeyCat);
        const auto readTheme = [&](const wchar_t* key, KeyboardTheme fallback) {
            return (KeyboardTheme)std::clamp((int)readDword(key, (DWORD)fallback), 0, (int)KeyboardTheme::DopeyBlue);
        };
        keyboardTheme = readTheme(L"KeyboardTheme", keyboardTheme);
        dopeyKeyboardTheme = readTheme(L"DopeyKeyboardTheme", dopeyKeyboardTheme);
        eyeTheme         = (EyeColorTheme)std::clamp((int)readDword(L"EyeTheme", (DWORD)eyeTheme), 0, 5);
        DWORD hasPos     = readDword(L"HasPos", 0);
        if (hasPos) {
            posX = (int)readDword(L"PosX", 0);
            posY = (int)readDword(L"PosY", 0);
        }
        RegCloseKey(hKey);
    }

    void saveToRegistry() const {
        HKEY hKey = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\KuroCat", 0, nullptr, 0, KEY_WRITE, nullptr, &hKey, nullptr) != ERROR_SUCCESS) return;
        auto writeDword = [&](const wchar_t* name, DWORD val) {
            RegSetValueExW(hKey, name, 0, REG_DWORD, (const BYTE*)&val, sizeof(val));
        };
        writeDword(L"AutoDeskMode", autoDeskMode);
        writeDword(L"ArcadeMode", arcadeMode);
        if (!autoDeskMode) writeDword(L"TabletMode", tabletMode);
        writeDword(L"ShowKeyBadges", showKeyBadges ? 1 : 0);
        writeDword(L"ShowMouseBadges", showMouseBadges ? 1 : 0);
        writeDword(L"ControlsVisible", showControls);
        writeDword(L"GreenScreenCapture", greenScreenCapture);
        writeDword(L"LiveCapture", liveCapture);
        writeDword(L"DoubleClickWake", doubleClickWake);
        writeDword(L"ShowKeyLegends", showKeyLegends ? 1 : 0);
        writeDword(L"FootEasterEgg", footEasterEgg ? 1 : 0);
        writeDword(L"PetInteraction", petInteraction ? 1 : 0);
        writeDword(L"HolidayOutfits", holidayOutfits ? 1 : 0);
        writeDword(L"CatCursors", catCursors ? 1 : 0);
        writeDword(L"Accessory", (DWORD)accessory);
        writeDword(L"FullClickThrough", fullClickThrough ? 1 : 0);
        writeDword(L"AlwaysOnTop", alwaysOnTop ? 1 : 0);
        writeDword(L"RunAsAdmin", runAsAdmin ? 1 : 0);
        writeDword(L"ScalePct", (DWORD)(scale * 100.0f + 0.5f));
        writeDword(L"CoatTheme", (DWORD)coatTheme);
        writeDword(L"KeyboardTheme", (DWORD)keyboardTheme);
        writeDword(L"DopeyKeyboardTheme", (DWORD)dopeyKeyboardTheme);
        writeDword(L"EyeTheme", (DWORD)eyeTheme);
        if (posX != -99999 && posY != -99999) {
            writeDword(L"HasPos", 1);
            writeDword(L"PosX", (DWORD)posX);
            writeDword(L"PosY", (DWORD)posY);
        }
        RegCloseKey(hKey);
    }
};

struct Spring1D {
    float value = 0.0f;
    float velocity = 0.0f;
    float target = 0.0f;

    explicit Spring1D(float v = 0.0f) : value(v), velocity(0.0f), target(v) {}

    void step(float dt, float stiffness = 260.0f, float damping = 22.0f) {
        float force = (target - value) * stiffness;
        float damp = velocity * damping;
        velocity += (force - damp) * dt;
        value += velocity * dt;
    }
};

struct Spring2D {
    Spring1D x;
    Spring1D y;

    explicit Spring2D(Pt p = {0.0f, 0.0f}) : x(p.x), y(p.y) {}
    Pt point() const { return { x.value, y.value }; }
    void setTarget(Pt p) { x.target = p.x; y.target = p.y; }
    void step(float dt, float stiffness = 340.0f, float damping = 25.0f) {
        x.step(dt, stiffness, damping);
        y.step(dt, stiffness, damping);
    }
};

/// A small weight on a loose spring, such as a pompom. It lives in screen space, so it trails
/// behind when its anchor moves for any reason and swings a few times once the anchor stops.
struct Dangle {
    void follow(Pt anchor, float dt) {
        if (!hanging_) mass_ = Spring2D(anchor);
        hanging_ = true;
        mass_.setTarget(anchor);
        mass_.step(dt, 100.0f, 4.6f);
        const float speed = std::hypot(mass_.x.velocity, mass_.y.velocity);
        if (speed > MaxSpeed) {
            mass_.x.velocity *= MaxSpeed / speed;
            mass_.y.velocity *= MaxSpeed / speed;
        }
        const Pt lag = {mass_.x.value - anchor.x, mass_.y.value - anchor.y};
        const float distance = std::hypot(lag.x, lag.y);
        if (distance > MaxLag) {
            mass_.x.value = anchor.x + lag.x * MaxLag / distance;
            mass_.y.value = anchor.y + lag.y * MaxLag / distance;
        }
    }

    /// How far the weight is from where it would rest, easing towards a limit of about 20.
    Pt offset() const {
        const float x = mass_.x.value - mass_.x.target, y = mass_.y.value - mass_.y.target;
        const float shorten = 1.0f / std::sqrt(1.0f + (x * x + y * y) / (22.0f * 22.0f));
        return {x * shorten, y * shorten};
    }

private:
    static constexpr float MaxSpeed = 380.0f, MaxLag = 44.0f;
    Spring2D mass_;
    bool hanging_ = false;
};

struct FloatingKeycap {
    std::wstring label;
    Pt position;
    Pt velocity;
    float age = 0.0f;
    float lifetime = 1.25f;
    float rotation = 0.0f;
    bool mouse = false;
};

struct PurrSparkle {
    Pt position;
    Pt velocity;
    float age = 0.0f;
    float lifetime = 0.9f;
    bool isSleepZ = false;
};

class CatPhysics {
public:
    static constexpr float CanvasWidth  = 360.0f;
    static constexpr float CanvasHeight = 320.0f;
    static constexpr Pt SeatAnchor      = { 184.0f, 226.0f };
    static constexpr Pt LeftPawRest     = { 164.0f, 235.0f };
    static constexpr Pt RightPawRest    = { 204.0f, 235.0f };
    static constexpr Pt HindFootRest    = { 214.0f, 234.0f };
    static constexpr Pt MouseBaseCenter = { 78.0f, 258.0f };
    static constexpr float BowlEnd = 2.86f;
    static constexpr double MealIdleSeconds = 10.0;
    static constexpr float IdleSeconds = 45.0f;

    Spring2D leftPaw{LeftPawRest};
    Spring2D rightPaw{RightPawRest};
    Spring2D hindFoot{HindFootRest};
    Spring1D hindFootActive{0.0f};

    Spring1D bodyShiftX{0.0f};
    Spring1D bodyTilt{0.0f};
    Spring1D bodySquash{1.0f};
    Spring1D headTilt{0.0f};
    Spring1D punchReach{0.0f}; // Negative brings the viewer's left fist forward.
    float jumpLift = 0;
    static constexpr float EggRadius = 59.0f;
    float eggRoll = 0; // Radians in the top-down canvas.
    float remainingRoll = 0;
    void rollEgg(float dx, float dy) {
        // Roll by arc length. Diagonal motion follows the dominant screen axis.
        const float direction = std::abs(dx) >= std::abs(dy) ? dx : dy;
        const float arc = std::copysign(std::hypot(dx, dy), direction) / EggRadius;
        const float before = eggRoll;
        if (arc * remainingRoll < 0) remainingRoll = 0;
        remainingRoll = std::clamp(remainingRoll + arc * 0.55f, -0.85f, 0.85f);
        eggRoll = std::remainder(eggRoll + arc * 0.45f, 6.2831853f);
        trailEgg(dx, dy, before);
    }
    void coastEgg(float dt) {
        const float next = remainingRoll * std::exp(-dt * 7.5f);
        eggRoll = std::remainder(eggRoll + remainingRoll - next, 6.2831853f);
        remainingRoll = next;
        for (auto& sample : eggTrail) sample.age += dt;
        eggTrail.erase(std::remove_if(eggTrail.begin(), eggTrail.end(),
                                      [](const EggTrailSample& s) { return s.age >= EggTrailLife; }),
                       eggTrail.end());
    }

    // Afterimages behind the rolling egg. Samples are where (and at what roll) the egg was, in
    // canvas units of total drag travel; the renderer draws them relative to the egg's travel.
    struct EggTrailSample { Pt travel; float roll; float age; };
    static constexpr float EggTrailLife = 0.20f;
    static constexpr float EggTrailSpacing = 26.0f;
    static constexpr size_t EggTrailMax = 6;
    Pt eggTravel{0.0f, 0.0f};
    std::vector<EggTrailSample> eggTrail;
    void resetEggTrail() {
        eggTravel = {0.0f, 0.0f};
        eggTrail.clear();
    }
    void trailEgg(float dx, float dy, float rollBefore) {
        const Pt from = eggTravel;
        eggTravel = {eggTravel.x + dx, eggTravel.y + dy};
        const Pt last = eggTrail.empty() ? from : eggTrail.back().travel;
        const float lastRoll = eggTrail.empty() ? rollBefore : eggTrail.back().roll;
        const float turn = std::remainder(eggRoll - lastRoll, 6.2831853f);
        const float gap = std::hypot(eggTravel.x - last.x, eggTravel.y - last.y);
        // A fast move drops evenly spaced ghosts along the way, each at its own roll.
        const int steps = std::min((int)EggTrailMax, (int)(gap / EggTrailSpacing));
        for (int i = 1; i <= steps; ++i) {
            const float t = (float)i / (float)steps;
            eggTrail.push_back({{last.x + (eggTravel.x - last.x) * t, last.y + (eggTravel.y - last.y) * t},
                                lastRoll + turn * t, 0.0f});
        }
        if (eggTrail.size() > EggTrailMax) eggTrail.erase(eggTrail.begin(), eggTrail.end() - EggTrailMax);
    }
    Spring1D headYaw{0.0f};
    Spring1D headPitch{0.0f};
    Spring1D headOffsetY{0.0f};
    Spring1D earTwitch{0.0f};

    Spring2D eyeGaze{{0.0f, 0.0f}};
    Spring1D pupilScale{1.0f};
    Spring1D huntIntensity{0.0f};
    Spring2D mouseOffset{{0.0f, 0.0f}};
    Spring1D mousePressLeft{0.0f};
    Spring1D mousePressRight{0.0f};
    static constexpr Pt ArcadePivot{110.0f, 266.0f};
    static constexpr Pt arcadeButtonCenter(int index) {
        const int column = index % 4;
        return {181.0f + 30.5f * column, (index < 4 ? 250.0f : 276.0f) + (column == 0 ? 4.0f : (column == 3 ? 3.0f : 0.0f))};
    }
    Spring2D arcadeStick{};
    int arcadeButton = -1;
    float arcadePressure = 0;
    float arcadeButtonPressure[8]{};
    Pt arcadeBall() const { return {ArcadePivot.x + arcadeStick.x.value, ArcadePivot.y - 23 + arcadeStick.y.value}; }

    bool leftPawOnMouse = false;
    bool leftPawTyping = false;
    bool rightPawTyping = false;

    std::unordered_map<PhysicalKey, float> keyGlow;
    std::vector<FloatingKeycap> floatingKeycaps;
    std::vector<PurrSparkle> sparkles;

    float time = 0.0f;
    float tailPhase = 0.0f;

    float petHeadIntensity = 0.0f;
    float petBodyIntensity = 0.0f;
    int totalPetSessions = 0;
    season::Outfit outfit = season::Outfit::None; // set from the local date once a second
    progress::Accessory accessory = progress::Accessory::None; // set from the settings once a second
    bool lateNight = false;      // set from the local time once a second
    bool quietCompanion = false; // while true the cat starts no idle motions of its own
    float sleepiness = 0.0f;

    /// Plays one stretch right away if the cat is awake at the desk. Returns whether it started.
    bool startStretch() {
        if (!usingDesk()) return false;
        idleMotions_.start(IdleMotion::Stretch, nowSeconds(), true);
        return true;
    }
    const IdlePose& idlePose() const { return idlePose_; }
    /// 0..1: heavy eyelids late at night while nobody uses the computer.
    float drowsiness() const { return drowsiness_; }

    static float ease(float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    bool resting() const { return sleeping_; }
    bool feeding() const { return treatAge_ >= 0.0f; }
    bool bowlVisible() const { return feeding() && treatAge_ < BowlEnd; }
    bool listening() const { return listening_; }
    bool atRest() const { return (resting() || listening()) && !feeding() && !ignoring(); }
    bool angry() const { return (bellyHovered_ && usingDesk()) || time < annoyedUntil_; }
    bool ignoring(double now = nowSeconds()) const { return now < ignoreUntil_; }
    float turnAway() const { return turnAway_; }
    bool facingAway() const { return turnAway_ == 1.0f && ignoring(); }
    float furPuff() const { return furPuff_; }
    float furPulseAge() const { return time - furPulseStarted_; }
    float backAngerPhase() const { return std::fmod(time - turnScoldTime_, 1.65f) / 1.65f; }
    float tailImpatience() const { return tailImpatience_; }
    float tailKeyReach() const { return tailKeyReach_; }
    float tailKeyDip() const { return tailKeyDip_; }
    Pt tailKeyPoint() const { return tailKeyPoint_; }
    float tailSlapTime() const { return tailSlapTime_; }
    float angerMarkProgress() const {
        const float turnAge = time - turnScoldTime_;
        if (turnAge < 1.48f) return turnAge / 1.48f;
        if (tailImpatience_ > 0.10f) return std::fmod(tailSlapTime_, 1.68f) / 0.90f;
        return 1.0f;
    }
    float headphones() const { return headsetFit_; }
    float musicEyes() const { return musicEyes_; }
    bool usingDesk() const { return !resting() && !feeding() && !listening() && !ignoring() && turnAway_ == 0.0f; }
    float breathingOffset() const { return std::sin(breathPhase_) * 1.6f; }
    float treatAge() const { return treatAge_; }
    bool guardingDango() const { return bowlVisible() && time < bowlScoldUntil_; }
    float dangoLowering() const {
        const float remaining = bowlScoldUntil_ - time;
        return ease((1.2f - remaining) / .16f) * ease(remaining / .18f);
    }
    void disturbDango(bool take) {
        bowlScoldUntil_ = take ? time : time + 1.2f;
        if (take) treatAge_ = BowlEnd;
    }
    float washLift() const {
        if (!feeding()) return idlePose_.wash;
        return ease((treatAge_ - 2.85f) / 0.42f) * ease((5.1f - treatAge_) / 0.44f);
    }

    void goToSleep() {
        treatAge_ = -1.0f;
        sleeping_ = true;
        restStarted_ = nowSeconds();
        clearDeskPose();
    }

    bool canResumeFromInput(double activity) const {
        return atRest() && activity > restStarted_;
    }

    void bounceAtRest() {
        bodySquash.velocity = sleeping_ ? -2.2f : -4.7f;
        headOffsetY.velocity = sleeping_ ? 550.0f : 230.0f;
        earTwitch.velocity += 2.4f;
    }

    void pokeBack() {
        const double now = nowSeconds();
        const bool continuing = now < backPuffUntil_;
        if (!continuing) furPuffTarget_ = furPuff_;
        if (continuing || furPuffTarget_ > 0.0f) {
            furPuffTarget_ = std::min(1.0f, furPuffTarget_ + 0.2f);
            furPulseStarted_ = time;
        }
        backPuffUntil_ = now + 2.0;
        bodySquash.velocity = -2.8f;
        headOffsetY.velocity = 310.0f;
    }

    void enterDopeySkin() {
        wakeUp();
        treatAge_ = -1;
        ignoreUntil_ = backPuffUntil_ = 0;
        turnProgress_ = turnAway_ = furPuff_ = furPuffTarget_ = 0;
        dopeyIdleTime_ = 0;
        clickedGesture_ = -1;
        clickedGestureUntil_ = 0;
        punchReach = Spring1D{};
        reachAge_ = missedReach_ = boxUntil_ = jumpLift = 0;
        clearDeskPose();
    }

    bool doingDopeyGesture() const { return time < clickedGestureUntil_ || time < boxUntil_ || reachAge_ > 0 || dopeyIdleTime_ >= 4; }

    void clickDopeyCat() {
        boxUntil_ = 0;
        clickedGesture_ = (clickedGesture_ + 1) % DopeyGestureCount;
        clickedGestureUntil_ = time + DopeyGestureDuration;
        dopeyIdleTime_ = 0;
    }

    void wakeUp() {
        sleeping_ = false;
        workSeconds_ = 0.0f;
        lastPetTime_ = nowSeconds();
        sleepZCooldown_ = 0.0f;
        sparkles.erase(std::remove_if(sparkles.begin(), sparkles.end(),
            [](const PurrSparkle& particle) { return particle.isSleepZ; }), sparkles.end());
    }

    void offerTreat(int extraMeals = 0) {
        if (feeding() || ignoring()) return;
        treatAge_ = 0.0f;
        mealSeconds_ = 10.0f + 5.0f * extraMeals;
        bowlScoldUntil_ = 0.0f;
        clearDeskPose();
        sparkles.erase(std::remove_if(sparkles.begin(), sparkles.end(),
            [](const PurrSparkle& particle) { return particle.isSleepZ; }), sparkles.end());
    }

    void listenToMusic(bool enabled) {
        listening_ = enabled;
        if (!enabled) return;
        restStarted_ = nowSeconds();
        lastPetTime_ = nowSeconds();
        workSeconds_ = 0.0f;
        treatAge_ = -1.0f;
        previousPulse_ = 0.0f;
        clearDeskPose();
    }

    bool breakDue(float elapsed, const InputEngine& engine, double now, bool overControl) {
        if (!usingDesk() || quietCompanion) return false;
        const bool working = engine.activelyUsed(now);
        if (working && !overControl) workSeconds_ += elapsed;
        return workSeconds_ >= workLimit_ ||
               (!working && now - std::max(engine.lastActivity(), lastPetTime_) >= IdleSeconds);
    }

    void disturbBowl() {
        flattenEars();
        bowlScoldUntil_ = time + 0.8f;
    }

    void takeBowl() {
        flattenEars();
        turnScoldTime_ = time;
        backPuffUntil_ = 0.0;
        airplaneUntil_ = time + 0.91f;
        treatAge_ = -1.0f;
        turnStarts_ = nowSeconds() + 0.58;
        ignoreUntil_ = turnStarts_ + 180.0;
        sparkles.clear();
        clearDeskPose();
    }

    float effectiveEyeClosure() const {
        float petClose = std::max(petHeadIntensity, petBodyIntensity * 0.62f);
        return std::min(1.0f, std::max({blinkProgress_, petClose, sleepiness * 1.12f, washLift(), musicEyes_ * 1.13f,
                                        idlePose_.eyes * 1.05f, drowsyEyes()}));
    }

    bool isHappyClosedEyes() const { return petHeadIntensity > 0.45f; }
    bool isBlissfulSquint() const { return petBodyIntensity > 0.35f && !isHappyClosedEyes(); }

    // Track the virtual desktop, including monitors with negative origins.
    struct InkPoint { Pt pos; bool startsStroke; };
    std::deque<InkPoint> ink;
    Pt tabletTip{183.0f, 263.0f};
    bool penDown = false;
    static constexpr float padLeft = 134, padRight = 311, padTop = 240, padBottom = 285;

    void sampleTablet(POINT cursor, bool down) {
        int width = std::max(1, GetSystemMetrics(SM_CXVIRTUALSCREEN) - 1);
        int height = std::max(1, GetSystemMetrics(SM_CYVIRTUALSCREEN) - 1);
        float u = std::clamp(float(cursor.x - GetSystemMetrics(SM_XVIRTUALSCREEN)) / width, 0.f, 1.f);
        float v = std::clamp(float(cursor.y - GetSystemMetrics(SM_YVIRTUALSCREEN)) / height, 0.f, 1.f);
        tabletTip = {padLeft + u*(padRight-padLeft), padTop + v*(padBottom-padTop)};
        if (down || penDown) {
            bool start = !penDown || ink.empty();
            if (start || std::hypot(ink.back().pos.x-tabletTip.x, ink.back().pos.y-tabletTip.y) > 0.18f) {
                ink.push_back({tabletTip, start});
                if (ink.size() > 2048) { ink.pop_front(); ink.front().startsStroke = true; }
            }
        }
        penDown = down;
    }

    Pt penGrip() const { return {tabletTip.x + 6, tabletTip.y - (penDown ? 11.f : 15.f)}; }

    // Nine display keys fit beside the tablet. Reuse released slots for other shortcuts.
    struct TabletKey {
        PhysicalKey key;
        double pressedAt = -10.0;
        bool held = false;
    };
    static constexpr int tabletKeyCount = 9;
    TabletKey tabletKeys[tabletKeyCount] = {{PhysicalKey::LeftControl}, {PhysicalKey::LeftShift},
        {PhysicalKey::LeftOption}, {PhysicalKey::Z}, {PhysicalKey::B}, {PhysicalKey::Space},
        {PhysicalKey::X}, {PhysicalKey::C}, {PhysicalKey::V}};
    int latestTabletKey = -1;

    static constexpr float tabletTop = 230.f, tabletHeight = 62.f, tabletDepth = 4.f;
    static constexpr float keypadLeft = 45.f, keyPitch = 18.f, keyHalf = 7.75f;
    static Pt tabletKeyCenter(int slot) {
        return {keypadLeft + tabletHeight * 0.5f + keyPitch * (slot % 3 - 1),
                tabletTop + tabletHeight * 0.5f + keyPitch * (slot / 3 - 1)};
    }

    static int tabletKeyAt(Pt point) {
        for (int i = 0; i < tabletKeyCount; ++i) {
            Pt center = tabletKeyCenter(i);
            if (std::abs(point.x-center.x) <= keyHalf && std::abs(point.y-center.y) <= keyHalf)
                return i;
        }
        return -1;
    }

    void pressTabletKey(PhysicalKey key, double now) {
        int choice = -1;
        for (int i = 0; i < tabletKeyCount; ++i) {
            if (tabletKeys[i].key == key) { choice = i; break; }
            if (!tabletKeys[i].held && (choice < 0 || tabletKeys[i].pressedAt < tabletKeys[choice].pressedAt))
                choice = i;
        }
        if (choice < 0) {
            choice = 0;
            for (int i = 1; i < tabletKeyCount; ++i)
                if (tabletKeys[i].pressedAt < tabletKeys[choice].pressedAt) choice = i;
        }
        tabletKeys[choice] = {key, now, true};
        latestTabletKey = choice;
    }

    void triggerKeyDown(PhysicalKey key, const CatSettings& settings) {
        if (!usingDesk()) return;
        if (settings.arcadeMode) {
            clickedGestureUntil_ = 0;
            static constexpr int buttonOrder[] = {0, 4, 1, 5, 2, 6, 3, 7};
            int button = 0;
            for (int i=0; i<8; ++i) {
                button = buttonOrder[arcadeNextButton_];
                arcadeNextButton_ = (arcadeNextButton_ + 1) % std::size(buttonOrder);
                auto occupied = std::any_of(arcadeKeyButtons_.begin(), arcadeKeyButtons_.end(),
                    [button,key](const auto& entry) { return entry.first != key && entry.second == button; });
                if (!occupied) break;
            }
            arcadeButton = arcadeLastButton_ = button;
            arcadeKeyButtons_[key] = button;
            arcadeTapUntil_[button] = time + 0.15f;
            return;
        }
        clickedGestureUntil_ = 0;
        double now = nowSeconds();
        if (settings.tabletMode) {
            pressTabletKey(key, now);
            leftPaw.y.velocity -= 85.f;
            earTwitch.velocity -= 1.5f;
            if (settings.showKeyBadges)
                spawnFloatingKeycap(keyBadgeLabel(key), tabletKeyCenter(latestTabletKey), now);
            return;
        }
        PhysicalKey vk = visualKeyOf(key);
        keyGlow[vk] = 1.0f;

        Pt pt = KeyboardLayout::canvasPointForKey(vk);
        hasLastTypedPoint_ = true;
        lastTypedPoint_ = pt;

        bool footTap = false, tailTap = false;
        if (settings.footEasterEgg && settings.coatTheme != CatCoatTheme::DopeyCat) {
            const size_t previousSpeed = typingTaps_.size();
            while (!typingTaps_.empty() && now - typingTaps_.front() >= 1.0) typingTaps_.pop_front();
            if (typingTaps_.empty()) typingBeat_ = 0;
            const int speed = static_cast<int>(typingTaps_.size()) + 1;
            const int beat = typingBeat_;
            typingBeat_ = (beat + 1) % 12;
            typingTaps_.push_back(now);
            tailTap = speed >= 11 && (previousSpeed < 11 || beat % 4 == 3) && tailImpatience_ <= 0.001f;
            footTap = !tailTap && speed >= 7 && (previousSpeed < 7 || beat % (speed >= 11 ? 4 : 3) == 2);
        }
        if (tailTap) {
            recentTailKey_ = vk;
            recentTailTime_ = now;
            tailKeyPoint_ = pt;
        } else if (footTap) {
            recentFootKey_ = vk;
            recentFootTime_ = now;
            hindFoot.y.velocity -= 135.0f;
        } else if (prefersViewerLeftPaw(key)) {
            recentLeftKey_ = vk;
            recentLeftTime_ = now;
            leftPaw.y.velocity -= 180.0f;
        } else {
            recentRightKey_ = vk;
            recentRightTime_ = now;
            rightPaw.y.velocity -= 180.0f;
        }

        bodySquash.velocity -= 1.3f;
        earTwitch.velocity += (prefersViewerLeftPaw(key) ? -3.8f : 3.8f);
        headTilt.velocity += (prefersViewerLeftPaw(key) ? -1.4f : 1.4f);
        pupilScale.target = 1.16f;

        if (settings.showKeyBadges) {
            spawnFloatingKeycap(keyBadgeLabel(key), pt, now);
        }
    }

    void triggerMouseClick(int button, bool isDown, const CatSettings& settings) {
        if (!usingDesk()) return;
        if (settings.arcadeMode) return;
        if (settings.tabletMode) {
            POINT cursor;
            if (button == 0 && GetCursorPos(&cursor)) sampleTablet(cursor, isDown);
            return;
        }
        if (isDown) {
            double now = nowSeconds();
            if (button == 0) {
                mousePressLeft.target = 1.0f;
                leftPaw.y.velocity += 130.0f;
            } else {
                mousePressRight.target = 1.0f;
                leftPaw.y.velocity += 110.0f;
            }
            pupilScale.target = 1.12f;
            earTwitch.velocity -= 2.2f;
            if (settings.showMouseBadges) {
                std::wstring lbl = (button == 0) ? L"\u5DE6\u952E" : (button == 1 ? L"\u53F3\u952E" : L"\u4E2D\u952E");
                Pt pt = { MouseBaseCenter.x + mouseOffset.point().x, MouseBaseCenter.y + mouseOffset.point().y - 6.0f };
                spawnFloatingKeycap(lbl, pt, now, true);
            }
        } else {
            if (button == 0) mousePressLeft.target = 0.0f;
            else mousePressRight.target = 0.0f;
        }
    }

    void setBellyHovered(bool hovered) {
        if (hovered && usingDesk() && !bellyHovered_) {
            petHeadIntensity = petBodyIntensity = 0.0f;
            lastPetTime_ = nowSeconds();
        }
        bellyHovered_ = hovered;
    }

    void stopPetting() { petHeadIntensity = petBodyIntensity = 0.0f; }

    void touchEar(bool left) {
        if (!usingDesk()) return;
        lastPetTime_ = nowSeconds();
        sleepiness = 0.0f;
        if (time - lastEarTouch_ < 0.24f) return;
        earFlick_[left ? 0 : 1].velocity += 12.0f;
        if (time - lastEarTouch_ < 1.1f && time - lastShake_ > 0.8f) {
            lastShake_ = time;
            annoyedUntil_ = time + 1.6f;
        }
        lastEarTouch_ = time;
    }

    float earAngle(bool left) const {
        int side = left ? 0 : 1;
        return earAngles_[side].value + earFlick_[side].value;
    }

    void registerPetStroke(Pt canvasPoint, float delta, bool isHead, const CatSettings& settings) {
        if (!settings.petInteraction || !usingDesk()) return;
        double now = nowSeconds();
        lastPetTime_ = now;
        sleepiness = 0.0f;

        float energy = std::min(delta / 26.0f, 0.35f);
        if (isHead) {
            petHeadIntensity = std::min(1.0f, petHeadIntensity + energy + 0.08f);
            petBodyIntensity = std::max(petBodyIntensity, petHeadIntensity * 0.6f);
        } else {
            petBodyIntensity = std::min(1.0f, petBodyIntensity + energy + 0.07f);
        }

        petStrokeAccum_ += delta;
        if (!isCurrentlyPetting_ && petStrokeAccum_ > 45.0f) {
            isCurrentlyPetting_ = true;
            totalPetSessions++;
        }

        float dx = (canvasPoint.x - SeatAnchor.x) / 60.0f;
        headTilt.target = std::clamp(dx * 0.16f, -0.18f, 0.18f);
        headOffsetY.velocity += 18.0f;
    }

    void step(float rawDt, const RECT& windowRect, InputEngine& engine, const CatSettings& settings,
              bool overControl = false, float musicPulse = 0.0f, bool soundPlaying = false) {
        float dt = std::min(rawDt, 1.0f / 25.0f);
        time += dt;
        double now = nowSeconds();
        if (ignoreUntil_ > 0.0 && now >= ignoreUntil_) {
            ignoreUntil_ = 0.0;
            backPuffUntil_ = 0.0;
            lastPetTime_ = now;
        }
        const bool sulking = ignoring(now);
        const float turnTarget = sulking && now >= turnStarts_ ? 1.0f : 0.0f;
        turnProgress_ += std::clamp(turnTarget - turnProgress_, -dt / 0.84f, dt / 0.84f);
        turnAway_ = ease(turnProgress_);
        const float puffTarget = now < backPuffUntil_ ? furPuffTarget_ : 0.0f;
        furPuff_ += std::clamp(puffTarget - furPuff_, -dt, dt * 4.5f);
        if (feeding() && time >= bowlScoldUntil_) {
            const bool dopeyMeal = settings.coatTheme == CatCoatTheme::DopeyCat;
            const bool eating = bowlVisible();
            const float end = dopeyMeal ? (eating ? BowlEnd : BowlEnd + 2.85f) : 5.24f;
            treatAge_ += eating ? dt * BowlEnd / mealSeconds_ * (dopeyMeal ? 2.2f : 1.0f) : dt;
            if (treatAge_ >= end) {
                treatAge_ = -1.0f;
                lastPetTime_ = nowSeconds();
            }
        }
        engine.pollMouse(dt);

        const auto& activeKeys = engine.activeKeys;
        const auto& orderedKeys = engine.pressedOrder;

        // 1. Petting decay & sparkles
        if (now - lastPetTime_ > 0.28) {
            petHeadIntensity = std::max(0.0f, petHeadIntensity - dt * 1.4f);
            petBodyIntensity = std::max(0.0f, petBodyIntensity - dt * 1.2f);
            if (petHeadIntensity < 0.05f && petBodyIntensity < 0.05f) {
                isCurrentlyPetting_ = false;
                petStrokeAccum_ = 0.0f;
            }
        } else if (petHeadIntensity > 0.55f || petBodyIntensity > 0.55f) {
            petSparkleCooldown_ -= dt;
            if (petSparkleCooldown_ <= 0.0f) {
                petSparkleCooldown_ = 0.42f;
                sparkles.push_back({
                    { SeatAnchor.x + randRange(-44.0f, 44.0f), 88.0f + randRange(-14.0f, 18.0f) },
                    { randRange(-10.0f, 10.0f), -24.0f },
                    0.0f, 0.9f, false
                });
            }
        }

        const bool deskActive = usingDesk();
        const bool dopey = settings.coatTheme == CatCoatTheme::DopeyCat;
        const bool arcade = settings.arcadeMode && deskActive;
        const bool typing = !dopey && deskActive && !arcade && engine.lastKeyActivityTime > 0.0 &&
                            now - engine.lastKeyActivityTime <= 2.0;
        if (typing) {
            if (typingSince_ < 0.0) typingSince_ = engine.lastKeyActivityTime;
        } else {
            typingSince_ = -1.0;
        }
        const bool impatient = typing && !quietCompanion && now - typingSince_ > 60.0;
        tailImpatience_ = dopey ? 0.0f : tailImpatience_ + ((impatient ? 1.0f : 0.0f) - tailImpatience_) * std::min(1.0f, dt * 6.0f);
        tailSlapTime_ = impatient || tailImpatience_ > 0.01f ? tailSlapTime_ + dt : 0.0f;
        const bool musicActive = listening() && !feeding() && !sulking;
        float targetSleep = resting() && !feeding() && !sulking ? 1.0f : 0.0f;
        sleepiness += (targetSleep - sleepiness) * dt * (targetSleep > sleepiness ? 3.0f : 5.0f);
        breathPhase_ += dt * (2.1f - 0.54f * sleepiness);
        headsetFit_ += ((musicActive ? 1.0f : 0.0f) - headsetFit_) * std::min(1.0f, dt * 12.0f);
        float close = musicActive && soundPlaying ? 1.0f : 0.0f;
        if (close == 0.0f) musicPulse = 0.0f;
        musicEyes_ += (close - musicEyes_) * std::min(1.0f, dt * 12.0f);
        musicSwayPhase_ += dt * (4.3f + 1.8f * musicPulse);
        if (musicPulse > 0.23f && previousPulse_ <= 0.23f) musicSide_ = -musicSide_;
        previousPulse_ = musicPulse;
        float sway = musicSide_ * musicPulse;
        float drift = std::sin(musicSwayPhase_) * musicEyes_;
        if (sleepiness > 0.86f && targetSleep > 0.86f) {
            sleepZCooldown_ -= dt;
            if (sleepZCooldown_ <= 0.0f) {
                sleepZCooldown_ = 2.8f;
                sparkles.push_back({ { SeatAnchor.x + 39.0f, 114.0f + headOffsetY.value },
                                     { 9.0f, -20.0f }, 0.0f, 1.4f, true });
            }
        }
        float lean = feeding() && time >= bowlScoldUntil_
            ? ease((treatAge_ - 0.25f) / 0.55f) * ease((2.73f - treatAge_) / 0.49f) : 0.0f;
        float bites = lean * (0.5f - 0.5f * std::cos(time * 6.55f));
        float lift = washLift();
        float wipe = ease((treatAge_ - 3.31f) / 0.25f) * (0.5f - 0.5f * std::cos((treatAge_ - 3.31f) * 11.5f));

        const float winScale = std::max(0.2f, (windowRect.right - windowRect.left) / CanvasWidth);
        const Pt cursor{(engine.lastCursorPos.x-windowRect.left)/winScale, (engine.lastCursorPos.y-windowRect.top)/winScale};
        stepIdleMotions(dt, now, cursor, engine, settings, overControl);

        // 2b. Fast Mouse Movement -> Hunting Mode (big round boba pupils + low crouch!)
        float mouseSpeed = std::hypot(engine.mouseVelocity.x, engine.mouseVelocity.y);
        if (deskActive && !arcade && mouseSpeed > 460.0f && petHeadIntensity < 0.25f && petBodyIntensity < 0.25f) {
            float boost = std::min(1.0f, (mouseSpeed - 460.0f) / 1100.0f);
            huntIntensity.target = std::min(1.0f, huntIntensity.target + (0.45f + boost * 1.15f) * dt);
            sleepiness = 0.0f;
        } else {
            huntIntensity.target = std::max(0.0f, huntIntensity.target - dt * 0.65f);
        }
        huntIntensity.target = std::max(huntIntensity.target, 0.9f * idlePose_.hunt);
        huntIntensity.step(dt, 85.0f, 16.0f);
        float hunt = std::clamp(huntIntensity.value, 0.0f, 1.0f);

        // 3. Limb assignment
        constexpr double tapHoldWindow = 0.14;
        bool mouseRecent = (now - engine.lastMouseMoveTime < 2.2) || engine.leftMouseDown || engine.rightMouseDown;
        bool mouseActivelyUsed = (now - engine.lastMouseMoveTime < 0.75) || engine.leftMouseDown || engine.rightMouseDown;
        bool extraTyping = !dopey && deskActive && !settings.tabletMode && !arcade && settings.footEasterEgg;
        PhysicalKey footKey = extraTyping && now - recentFootTime_ < 0.20 ? recentFootKey_ : PhysicalKey::None;
        double tailAge = now - recentTailTime_;
        bool tailTyping = extraTyping && !impatient && tailImpatience_ <= 0.001f &&
                          recentTailKey_ != PhysicalKey::None && tailAge < 0.24;
        tailKeyReach_ = tailTyping ? ease((float)(tailAge / 0.075)) * ease((float)((0.24 - tailAge) / 0.095)) : 0.0f;
        tailKeyDip_ = tailTyping ? ease((float)((tailAge - 0.05) / 0.042)) : 0.0f;
        auto assignedToExtra = [&](PhysicalKey key) {
            PhysicalKey visual = visualKeyOf(key);
            return visual == footKey || (tailTyping && visual == recentTailKey_);
        };

        std::vector<PhysicalKey> leftCands, rightCands;
        if (deskActive) {
            for (PhysicalKey k : orderedKeys) {
                if (assignedToExtra(k)) continue;
                if (prefersViewerLeftPaw(k)) leftCands.push_back(k);
                else rightCands.push_back(k);
            }
        }

        PhysicalKey leftKey = leftCands.empty() ? PhysicalKey::None : leftCands.back();
        PhysicalKey rightKey = rightCands.empty() ? PhysicalKey::None : rightCands.back();

        if (leftKey == PhysicalKey::None && rightCands.size() >= 2 && !mouseActivelyUsed) {
            auto sorted = rightCands;
            std::sort(sorted.begin(), sorted.end(), [](PhysicalKey a, PhysicalKey b) {
                return KeyboardLayout::canvasPointForKey(a).x < KeyboardLayout::canvasPointForKey(b).x;
            });
            leftKey = sorted.front();
            rightKey = sorted.back();
        } else if (rightKey == PhysicalKey::None && leftCands.size() >= 2) {
            auto sorted = leftCands;
            std::sort(sorted.begin(), sorted.end(), [](PhysicalKey a, PhysicalKey b) {
                return KeyboardLayout::canvasPointForKey(a).x < KeyboardLayout::canvasPointForKey(b).x;
            });
            leftKey = sorted.front();
            rightKey = sorted.back();
        }

        if (leftKey == PhysicalKey::None && recentLeftKey_ != PhysicalKey::None &&
            now - recentLeftTime_ < tapHoldWindow && !assignedToExtra(recentLeftKey_)) {
            leftKey = recentLeftKey_;
        }
        if (rightKey == PhysicalKey::None && recentRightKey_ != PhysicalKey::None &&
            now - recentRightTime_ < tapHoldWindow && !assignedToExtra(recentRightKey_)) {
            rightKey = recentRightKey_;
        }

        // Subtle mini-mouse movement
        mouseOffset.setTarget(deskActive ? Pt{
            std::clamp(engine.mouseVelocity.x * 0.0045f, -5.5f, 5.5f),
            std::clamp(engine.mouseVelocity.y * 0.0045f, -4.5f, 4.5f)
        } : Pt{});
        mouseOffset.step(dt, 120.0f, 16.0f);
        mousePressLeft.step(dt, 400.0f, 24.0f);
        mousePressRight.step(dt, 400.0f, 24.0f);

        Pt liveMouse = { MouseBaseCenter.x + mouseOffset.point().x, MouseBaseCenter.y + mouseOffset.point().y };

        if (leftKey != PhysicalKey::None) {
            leftPaw.setTarget(KeyboardLayout::canvasPointForKey(leftKey));
            leftPawTyping = true;
            leftPawOnMouse = false;
        } else if (mouseRecent && sleepiness < 0.3f) {
            leftPaw.setTarget({ liveMouse.x + 2.0f, liveMouse.y - 3.0f });
            leftPawTyping = false;
            leftPawOnMouse = true;
        } else {
            leftPaw.setTarget(dopey ? Pt{SeatAnchor.x + bodyShiftX.value - 15.0f, 184.0f + breathingOffset()} : LeftPawRest);
            leftPawTyping = false;
            leftPawOnMouse = false;
        }

        if (rightKey != PhysicalKey::None) {
            rightPaw.setTarget(KeyboardLayout::canvasPointForKey(rightKey));
            rightPawTyping = true;
        } else {
            rightPaw.setTarget(dopey ? Pt{SeatAnchor.x + bodyShiftX.value + 15.0f, 184.0f + breathingOffset()} : RightPawRest);
            rightPawTyping = false;
        }

        if (footKey != PhysicalKey::None) {
            hindFoot.setTarget(KeyboardLayout::canvasPointForKey(footKey));
            hindFootActive.target = 1.0f;
        } else {
            hindFoot.setTarget(HindFootRest);
            hindFootActive.target = 0.0f;
        }

        if (settings.tabletMode && deskActive) {
            if (overControl) penDown = false;
            else sampleTablet(engine.lastCursorPos, engine.leftMouseDown);
            for (auto& cap : tabletKeys) cap.held = activeKeys.count(cap.key) != 0;
            int target = latestTabletKey;
            if (target >= 0 && !tabletKeys[target].held && now - tabletKeys[target].pressedAt > 0.32) {
                target = -1;
                for (int i = 0; i < tabletKeyCount; ++i)
                    if (tabletKeys[i].held && (target < 0 || tabletKeys[i].pressedAt > tabletKeys[target].pressedAt))
                        target = i;
            }
            Pt rest = {keypadLeft + tabletHeight - 5.f, tabletTop - 2.f};
            Pt aim = target < 0 ? rest : tabletKeyCenter(target);
            // Land on the upper rim so the paw doesn't cover the active label.
            if (target >= 0) aim.y -= keyHalf;
            leftPaw.setTarget(aim);
            rightPaw.setTarget(penGrip());
            leftPawOnMouse = rightPawTyping = false;
            leftPawTyping = target >= 0;
            hindFootActive.target = 0;
        }
        if (!deskActive) {
            leftPawOnMouse = leftPawTyping = rightPawTyping = false;
            hindFootActive.target = 0.0f;
            if (dopey && musicActive) {
                leftPaw.setTarget({SeatAnchor.x - 15.0f, 184.0f});
                rightPaw.setTarget({SeatAnchor.x + 15.0f, 184.0f});
            } else {
                leftPaw.setTarget({SeatAnchor.x - 17.0f - 7.0f * lean, 231.0f - 7.0f * sleepiness});
                rightPaw.setTarget({SeatAnchor.x + 17.0f + 7.0f * lean + lift * (-7.0f + 17.0f * wipe),
                                    231.0f - 7.0f * sleepiness - lift * (75.0f + 16.0f * wipe)});
            }
        }
        if (!dopey || !deskActive) clickedGestureUntil_ = 0;
        const bool clickedGesture = time < clickedGestureUntil_;
        const double lastKey = std::max(engine.lastKeyActivityTime, engine.lastKeyReleaseTime);
        const bool canReach = dopey && deskActive && settings.petInteraction && activeKeys.empty() &&
            (lastKey == 0 || now - lastKey >= 0.65) && !engine.leftMouseDown && !engine.rightMouseDown && !overControl;
        if (!canReach) boxUntil_ = 0;
        // Anchor the hover band to the standing pose so the jump cannot move it out from under the cursor.
        const bool reaching = canReach && !clickedGesture && time >= boxUntil_ &&
            std::abs(cursor.x - SeatAnchor.x) <= 110 && cursor.y >= -68 && cursor.y <= 92;
        if (reaching) {
            reachAge_ += dt;
            const auto touches = [cursor](Pt paw) { return std::hypot(paw.x-cursor.x, paw.y-cursor.y) <= 15.2f; };
            missedReach_ = touches(leftPaw.point()) || touches(rightPaw.point()) ? 0 : missedReach_ + rawDt;
            if (missedReach_ >= 5) {
                boxUntil_ = time + DopeyGestureDuration;
                reachAge_ = missedReach_ = 0;
            }
        } else {
            reachAge_ = missedReach_ = 0;
        }
        dopeyIdleTime_ = dopey && deskActive && !arcade && !clickedGesture && reachAge_ == 0 && time >= boxUntil_ &&
            !engine.activelyUsed(now) && !overControl ? dopeyIdleTime_ + dt : 0;
        GestureHead gestureHead{};
        punchReach.target = 0;
        if (reachAge_ == 0) jumpLift *= std::max(0.0f, 1 - dt * 16);
        if (doingDopeyGesture()) {
            leftPawOnMouse = leftPawTyping = rightPawTyping = false;
            const float elapsed = dopeyIdleTime_ - 4;
            if (reachAge_ > 0) gestureHead = poseReach(cursor);
            else if (time < boxUntil_) gestureHead = poseDopeyHands(4, DopeyGestureDuration - (boxUntil_ - time));
            else if (clickedGesture) gestureHead = poseDopeyHands(clickedGesture_, DopeyGestureDuration - (clickedGestureUntil_ - time));
            else gestureHead = poseDopeyHands(static_cast<int>(elapsed / 6) % DopeyGestureCount, std::fmod(elapsed, 6.0f));
        }
        updateArcade(dt, arcade && !doingDopeyGesture(), overControl, engine);
        poseIdlePaws(cursor, dopey);
        leftPaw.step(dt, 360.0f, 24.0f);
        if (dopey) punchReach.step(dt, 360.0f, 24.0f);
        rightPaw.step(dt, 360.0f, 24.0f);
        hindFoot.step(dt, 320.0f, 22.0f);
        hindFootActive.step(dt, 260.0f, 22.0f);

        // 4. Body lean, squash & ear motion
        float targetShiftX = 0.0f, targetBodyTilt = 0.0f;
        if (leftPawOnMouse && !rightPawTyping) {
            targetShiftX = -10.0f;
            targetBodyTilt = -0.075f;
        } else if (leftPawOnMouse && rightPawTyping) {
            targetShiftX = -3.0f;
            targetBodyTilt = (rightPaw.point().x - 196.0f) * 0.0008f;
        } else if (leftPawTyping || rightPawTyping) {
            float avgX = ((leftPawTyping ? leftPaw.point().x : 184.0f) + (rightPawTyping ? rightPaw.point().x : 184.0f)) * 0.5f;
            targetShiftX = (avgX - 184.0f) * 0.14f;
            targetBodyTilt = (avgX - 184.0f) * 0.0011f;
        }
        if (arcade && !doingDopeyGesture()) {
            targetShiftX = arcadeStick.x.value * 0.30f;
            targetBodyTilt = arcadeStick.x.value * 0.006f;
        }
        bodyShiftX.target = std::clamp(targetShiftX, -16.0f, 16.0f);
        targetBodyTilt += gestureHead.tilt * 0.55f;
        bodyTilt.target = std::clamp(targetBodyTilt, -0.12f, 0.12f) + 0.045f * sleepiness
            + (dopey ? 0.0f : 0.075f * sway + 0.041f * drift);
        bodySquash.target = 1.0f - hunt * 0.11f - 0.20f * sleepiness - 0.12f * lean;
        headOffsetY.target = (leftPawTyping || rightPawTyping) ? 3.5f
            : (sleepiness * 28.0f + hunt * 10.5f + lean * 45.0f + bites * 5.5f + lift * 4.0f + 9.0f * musicPulse + gestureHead.drop);
        bodyTilt.target += idlePose_.lean;
        bodySquash.target += idlePose_.squash;
        headOffsetY.target += idlePose_.drop + drowsyNod();
        earTwitch.target = 0.0f;

        bodyShiftX.step(dt, 140.0f, 18.0f);
        bodyTilt.step(dt, 140.0f, 18.0f);
        bodySquash.step(dt, 280.0f, 18.0f);
        headOffsetY.step(dt, 180.0f, 19.0f);
        float joy = std::max(petHeadIntensity, petBodyIntensity);
        float backEars = ease((turnAway_ - 0.65f) / 0.35f);
        for (int i = 0; i < 2; ++i) {
            float phase = time * 2.1f + i * 0.28f;
            float angle = 0.22f + 0.07f * std::sin(phase)
                        + bodyTilt.value * (i ? 1.0f : -1.0f);
            angle += joy * (-0.30f + 0.18f * std::sin(time * 7.0f + i));
            angle += sleepiness * (0.27f + 0.06f * std::sin(time * 1.3f + i));
            if (time < annoyedUntil_) angle = 0.83f + 0.13f * std::sin(time * 6.0f + i * 2.0f);
            if (time < airplaneUntil_ || (bellyHovered_ && deskActive)) angle = 1.54f;
            earAngles_[i].target = angle + (0.64f - angle) * backEars;
            earAngles_[i].step(dt, 190.0f, 19.0f);
            earFlick_[i].step(dt, 420.0f, 9.0f);
        }
        earTwitch.step(dt, 320.0f, 16.0f);

        // 5. 2.5D Head Turning (Yaw + Pitch) & Eye Tracking (Windows screen Y is top-down!)
        bool typingRecently = !activeKeys.empty() || (now - engine.lastKeyActivityTime < 0.65);
        bool mouseMovedRecently = (now - engine.lastMouseMoveTime < 1.2);
        Pt eyeOrigin = { SeatAnchor.x + bodyShiftX.value, 124.0f + headOffsetY.value };

        float headScreenX = (float)windowRect.left + eyeOrigin.x * winScale;
        float headScreenY = (float)windowRect.top  + eyeOrigin.y * winScale;

        float curDx = ((float)engine.lastCursorPos.x - headScreenX) / 290.0f;
        float curDy = ((float)engine.lastCursorPos.y - headScreenY) / 260.0f;
        float curMag = std::hypot(curDx, curDy);
        float clampedCur = std::min(1.0f, curMag);
        float cursorNX = curMag > 0.001f ? (curDx / curMag) * clampedCur : 0.0f;
        float cursorNY = curMag > 0.001f ? (curDy / curMag) * clampedCur : 0.0f;

        float lookX = cursorNX, lookY = cursorNY;
        if (arcade && !doingDopeyGesture()) {
            lookX = arcadeStick.x.value * 0.026f;
            lookY = -0.12f + 0.055f * arcadePressure;
        } else if (typingRecently && !mouseMovedRecently && hasLastTypedPoint_) {
            lookX = std::clamp((lastTypedPoint_.x - eyeOrigin.x) / 95.0f, -0.85f, 0.85f);
            lookY = std::clamp((lastTypedPoint_.y - eyeOrigin.y) / 125.0f, -0.3f, 0.92f);
        } else if (typingRecently && mouseMovedRecently && hasLastTypedPoint_) {
            float kdx = std::clamp((lastTypedPoint_.x - eyeOrigin.x) / 95.0f, -0.85f, 0.85f);
            lookX = cursorNX * 0.72f + kdx * 0.28f;
            lookY = cursorNY * 0.72f + 0.25f;
        }

        if (feeding()) {
            headYaw.target = 0.22f * lift;
            headPitch.target = 0.51f * lean + 0.16f * lift;
        } else if (musicActive) {
            headYaw.target = 0.42f * sway + 0.21f * drift;
            headPitch.target = 0.12f + 0.72f * musicPulse;
        } else if (resting() || sulking) {
            headYaw.target = 0.0f;
            headPitch.target = 0.29f * sleepiness;
        } else {
            headYaw.target = std::clamp(lookX, -1.0f, 1.0f);
            headPitch.target = std::clamp(lookY, -1.0f, 1.0f);
        }
        headYaw.target += (idlePose_.yaw - headYaw.target) * idlePose_.hold;
        headPitch.target += (idlePose_.pitch - headPitch.target) * idlePose_.hold + 0.05f * drowsyNod();
        float headStiff = 88.0f + hunt * 75.0f;
        float headDamp  = 14.5f + hunt * 4.5f;
        headYaw.step(dt, headStiff, headDamp);
        headPitch.step(dt, headStiff, headDamp);

        if (now - lastPetTime_ > 0.28) {
            headTilt.target = bodyTilt.target * 0.45f + headYaw.value * (0.11f + hunt * 0.05f) - headYaw.value * headPitch.value * 0.04f;
        }
        if (doingDopeyGesture()) headTilt.target = gestureHead.tilt;
        if (!deskActive) headTilt.target = 0.115f * sleepiness + 0.21f * lift;
        if (musicActive) headTilt.target = 0.24f * sway + 0.11f * drift;
        if (arcade && !doingDopeyGesture()) headTilt.target = arcadeStick.x.value * 0.008f + 0.022f * arcadePressure;
        headTilt.target += (idlePose_.tilt - headTilt.target) * idlePose_.hold;
        float shakeAge = time - lastShake_;
        if (deskActive && shakeAge < 0.5f) {
            headTilt.velocity += dt * 115.0f * std::cos(shakeAge * 30.0f) * (1.0f - shakeAge * 2.0f);
        }
        headTilt.step(dt, 130.0f, 16.0f);

        eyeGaze.setTarget(musicActive ? Pt{0.16f * sway, 0.1f} :
            (feeding() ? Pt{0.08f * lift, 0.65f * lean} :
            (deskActive ? Pt{lookX * 0.88f, lookY * 0.85f} : Pt{})));
        eyeGaze.step(dt, 210.0f + hunt * 80.0f, 21.0f);

        if (!deskActive) {
            pupilScale.target = 1.0f;
        } else if (hindFootActive.value > 0.3f) {
            pupilScale.target = 1.24f;
        } else if (now - engine.lastKeyActivityTime > 0.45 && now - engine.lastMouseClickTime > 0.45) {
            pupilScale.target = 1.0f;
        }
        pupilScale.step(dt, 150.0f, 18.0f);

        // 6. Blinking (no blinking during locked-on hunting!)
        if (isBlinking_) {
            blinkTimer_ += dt;
            constexpr float blinkDur = 0.14f;
            if (blinkTimer_ >= blinkDur) {
                isBlinking_ = false;
                blinkProgress_ = 0.0f;
                nextBlinkTime_ = time + randRange(2.6f, 5.6f);
            } else {
                blinkProgress_ = std::sin((blinkTimer_ / blinkDur) * 3.14159265f);
            }
        } else if (time >= nextBlinkTime_ && sleepiness < 0.5f && petHeadIntensity < 0.3f && hunt < 0.35f) {
            isBlinking_ = true;
            blinkTimer_ = 0.0f;
        }

        hangClothes({windowRect.left / winScale, windowRect.top / winScale}, dt);

        // 7. Tail wag speed
        float kpmBoost = deskActive ? std::min(2.4f, (float)engine.currentKPM() / 160.0f) : 0.0f;
        float petBoost = std::max(petHeadIntensity, petBodyIntensity) * 1.4f;
        float tailSpeed = (1.85f + kpmBoost + petBoost + hunt * 2.8f) * (1.0f - sleepiness * 0.86f);
        if (!dopey) tailPhase += dt * tailSpeed;

        // 8. Keycap glow decay
        std::unordered_set<PhysicalKey> visualActive;
        if (deskActive && !arcade) {
            for (PhysicalKey k : activeKeys) visualActive.insert(visualKeyOf(k));
        }
        for (auto it = keyGlow.begin(); it != keyGlow.end(); ) {
            if (visualActive.count(it->first)) {
                it->second = 1.0f;
                ++it;
            } else {
                it->second -= dt * 4.5f;
                if (it->second <= 0.01f) it = keyGlow.erase(it);
                else ++it;
            }
        }
        for (PhysicalKey vk : visualActive) keyGlow[vk] = 1.0f;

        // 9. Floating keycaps
        for (int i = (int)floatingKeycaps.size() - 1; i >= 0; --i) {
            auto& b = floatingKeycaps[i];
            b.age += dt;
            b.position.x += b.velocity.x * dt;
            b.position.y += b.velocity.y * dt;
            b.velocity.x *= (1.0f - dt * 2.4f);
            b.velocity.y *= (1.0f - dt * 1.6f);
            if (b.age >= b.lifetime) floatingKeycaps.erase(floatingKeycaps.begin() + i);
        }

        // 10. Sparkles / Sleep Z
        for (int i = (int)sparkles.size() - 1; i >= 0; --i) {
            auto& sp = sparkles[i];
            sp.age += dt;
            sp.position.x += sp.velocity.x * dt;
            sp.position.y += sp.velocity.y * dt;
            if (sp.age >= sp.lifetime) sparkles.erase(sparkles.begin() + i);
        }
    }

    /// The Santa hat's pompom or the loose end of the scarf.
    const Dangle& dangle() const { return dangle_; }

private:
    Dangle dangle_;

    /// Moves the dangling part of the outfit along with the head and the window. The head follows
    /// CatRenderer::headPosition without the breathing.
    void hangClothes(Pt window, float dt) {
        constexpr float Pi = 3.14159265f;
        Pt anchor = {window.x + SeatAnchor.x + bodyShiftX.value + bodyTilt.value * 36.0f + headYaw.value * 7.5f
                         + 21.0f * std::sin(turnAway_ * Pi),
                     window.y + 126.0f + headOffsetY.value + headPitch.value * 4.8f - jumpLift};
        if (outfit == season::Outfit::SantaHat) {
            anchor.x += headYaw.value * 4.0f + 40.0f * std::sin(headTilt.value) - 29.0f * std::cos(turnAway_ * Pi);
            anchor.y += headPitch.value * 2.0f - 29.0f * std::sin(headTilt.value) - 40.0f;
        } else {
            anchor.x -= 45.0f * std::sin((headTilt.value + bodyTilt.value) * 0.5f);
        }
        dangle_.follow(anchor, dt);
    }

    IdleMotions idleMotions_;
    IdlePose idlePose_;
    float drowsiness_ = 0.0f;

    float drowsyEyes() const { return drowsiness_ * (0.50f + 0.035f * drowsyNod()); }

    /// The head sinks for a few seconds, then jerks back up.
    float drowsyNod() const {
        const float phase = std::fmod(time, 5.2f) / 5.2f;
        return 9.0f * drowsiness_ * ease(phase / 0.84f) * (1.0f - ease((phase - 0.88f) / 0.07f));
    }

    void stepIdleMotions(float dt, double now, Pt cursor, const InputEngine& engine,
                         const CatSettings& settings, bool overControl) {
        const bool dopey = settings.coatTheme == CatCoatTheme::DopeyCat; // has idle gestures of its own
        const bool disturbed = overControl || angry() || petHeadIntensity > 0.0f || petBodyIntensity > 0.0f;
        const bool idle = usingDesk() && !dopey && !settings.arcadeMode && !quietCompanion && !disturbed &&
                          !engine.activelyUsed(now);
        // The pointer may keep moving while the cat hunts it; anything else means the user is back.
        const double input = idleMotions_.current() == IdleMotion::Chase
            ? std::max(engine.lastKeyActivityTime, engine.lastMouseClickTime) : engine.lastActivity();
        const bool interrupted = disturbed || quietCompanion || input > idleMotions_.startedAt();
        const bool pointerNear = std::hypot(cursor.x - SeatAnchor.x, cursor.y - 150.0f) < 520.0f;
        idleMotions_.step(dt, now, usingDesk(), idle, interrupted, !settings.tabletMode, pointerNear, lateNight,
                          randRange(0.0f, 1.0f), randRange(0.0f, 1.0f));
        idlePose_ = idleMotions_.pose();
        const bool drowsy = idle && lateNight;
        drowsiness_ += ((drowsy ? 1.0f : 0.0f) - drowsiness_) * std::min(1.0f, dt * (drowsy ? 0.7f : 9.0f));
    }

    void poseIdlePaws(Pt cursor, bool dopey) {
        const IdlePose& pose = idlePose_;
        auto toward = [](Spring2D& paw, Pt goal, float amount) {
            paw.x.target += (goal.x - paw.x.target) * amount;
            paw.y.target += (goal.y - paw.y.target) * amount;
        };
        const float x = SeatAnchor.x + bodyShiftX.value;
        if (pose.arms > 0.0f) {
            leftPawOnMouse = leftPawTyping = rightPawTyping = false;
            const float spread = dopey ? 62.0f : 58.0f, top = dopey ? 76.0f : 80.0f;
            toward(leftPaw, {x - spread, top}, pose.arms);
            toward(rightPaw, {x + spread, top}, pose.arms);
        }
        if (pose.wash > 0.0f && !feeding()) {
            toward(rightPaw, {x + 10.0f + 17.0f * pose.wipe, 160.0f - 22.0f * pose.wipe}, pose.wash);
        }
        if (pose.swat > 0.0f) {
            const bool left = cursor.x < x;
            const Pt shoulder{x + (left ? -20.0f : 20.0f), 182.0f};
            const float dx = cursor.x - shoulder.x, dy = cursor.y - shoulder.y;
            const float distance = std::max(1.0f, std::hypot(dx, dy)), reach = std::min(distance, 66.0f);
            toward(left ? leftPaw : rightPaw,
                   {shoulder.x + dx / distance * reach, std::min(262.0f, shoulder.y + dy / distance * reach)}, pose.swat);
        }
    }

    std::unordered_map<PhysicalKey, int> arcadeKeyButtons_;
    float arcadeTapUntil_[8]{};
    size_t arcadeNextButton_ = 0;
    int arcadeLastButton_ = 1;

    void updateArcade(float dt, bool playing, bool overControl, const InputEngine& engine) {
        if (!playing) {
            arcadeStick.setTarget({});
            arcadeButton = -1;
            arcadePressure = 0;
            arcadeKeyButtons_.clear();
            arcadeNextButton_ = 0;
            std::fill(std::begin(arcadeTapUntil_), std::end(arcadeTapUntil_), 0.0f);
            std::fill(std::begin(arcadeButtonPressure), std::end(arcadeButtonPressure), 0.0f);
            arcadeStick.step(dt, 200.0f, 20.0f);
            return;
        }

        const float speed = std::hypot(engine.mouseVelocity.x, engine.mouseVelocity.y);
        const float gain = overControl || speed < 18.0f ? 0.0f : 1.0f / std::max(420.0f, speed);
        arcadeStick.setTarget({engine.mouseVelocity.x * 10.0f * gain, engine.mouseVelocity.y * 7.0f * gain});
        arcadeStick.step(dt, 200.0f, 20.0f);

        bool held[8]{};
        for (auto it=arcadeKeyButtons_.begin(); it!=arcadeKeyButtons_.end();) {
            if (engine.activeKeys.count(it->first)) {
                held[it->second] = true;
                ++it;
            } else {
                it = arcadeKeyButtons_.erase(it);
            }
        }
        bool pressed[8]{};
        int latest = -1;
        arcadePressure = 0;
        for (int i=0; i<8; ++i) {
            pressed[i] = held[i] || time < arcadeTapUntil_[i];
            float target = pressed[i] ? 1.0f : 0.0f;
            arcadeButtonPressure[i] += std::clamp(target - arcadeButtonPressure[i], -dt*15.0f, dt*22.0f);
            arcadePressure = std::max(arcadePressure, arcadeButtonPressure[i]);
            if (pressed[i] && (latest < 0 || arcadeTapUntil_[i] > arcadeTapUntil_[latest])) latest = i;
        }
        if (arcadeButton < 0 || !pressed[arcadeButton]) arcadeButton = latest;
        if (arcadeButton >= 0) arcadeLastButton_ = arcadeButton;
        Pt ball = arcadeBall(), button = arcadeButtonCenter(arcadeLastButton_);
        leftPaw.setTarget({ball.x, ball.y - 7.0f});
        rightPaw.setTarget({button.x, button.y - 12.0f + 9.0f * arcadeButtonPressure[arcadeLastButton_]});
        leftPawTyping = rightPawTyping = leftPawOnMouse = false;
        hindFootActive.target = 0;
    }
    static constexpr float workLimit_ = 25.0f * 60.0f;
    float workSeconds_ = 0.0f;
    double restStarted_ = 0.0;
    double typingSince_ = -1.0;
    float tailImpatience_ = 0.0f;
    float tailSlapTime_ = 0.0f;
    bool bellyHovered_ = false;
    bool sleeping_ = false;
    bool listening_ = false;
    float headsetFit_ = 0.0f;
    float musicEyes_ = 0.0f;
    float musicSwayPhase_ = 0.0f;
    float previousPulse_ = 0.0f;
    float musicSide_ = 1.0f;
    float treatAge_ = -1.0f;
    float mealSeconds_ = 10.0f;
    float bowlScoldUntil_ = 0.0f;
    float turnAway_ = 0.0f;
    float turnProgress_ = 0.0f;
    float turnScoldTime_ = -2.0f;
    float furPuffTarget_ = 0.0f;
    double backPuffUntil_ = 0.0;
    float furPuff_ = 0.0f;
    float furPulseStarted_ = -2.0f;
    std::deque<double> typingTaps_;
    int typingBeat_ = 0;
    PhysicalKey recentFootKey_ = PhysicalKey::None, recentTailKey_ = PhysicalKey::None;
    double recentFootTime_ = -1.0, recentTailTime_ = -1.0;
    Pt tailKeyPoint_{};
    float tailKeyReach_ = 0.0f, tailKeyDip_ = 0.0f;
    double turnStarts_ = 0.0;
    double ignoreUntil_ = 0.0;
    float dopeyIdleTime_ = 0;
    float reachAge_ = 0, missedReach_ = 0, boxUntil_ = 0;
    static constexpr float DopeyGestureDuration = 3.4f;
    static constexpr int DopeyGestureCount = 5;
    int clickedGesture_ = -1;
    float clickedGestureUntil_ = 0;

    struct GestureFrame {
        float time;
        Pt left, right;
        float rollDegrees, headDrop;
        float reach = 0;
    };

    struct GestureHead { float tilt, drop; };

    GestureHead poseReach(Pt cursor) {
        const float beat = std::fmod(reachAge_, 1.08f);
        const float flight = std::clamp((beat - 0.15f) / 0.66f, 0.0f, 1.0f);
        const float arc = 4 * flight * (1 - flight);
        const float dip = beat < 0.15f ? std::sin(beat * 3.141593f / 0.15f) :
            std::sin(std::clamp((beat - 0.81f) / 0.18f, 0.0f, 1.0f) * 3.141593f);
        jumpLift = 36 * arc - 4 * dip;
        const float stretch = ease(arc);
        const float x = SeatAnchor.x + bodyShiftX.value;
        const float center = x + std::clamp(cursor.x - x, -48.0f, 48.0f) * stretch;
        const float spread = 23 - 12 * stretch + 32 * std::sin(stretch * 3.141593f);
        const float y = 183 - jumpLift + (std::max(cursor.y, 61.0f) - 147) * stretch;
        leftPaw.setTarget({center - spread, y});
        rightPaw.setTarget({center + spread, y});
        return {(cursor.x - x) * 0.0013f * arc, 3 * dip - 3 * arc};
    }

    GestureHead poseDopeyHands(int gesture, float t) {
        static constexpr GestureFrame wave[] = {
            {0.00f, {-15, 0}, {15, 0}, 0, 0},
            {0.15f, {-18, 5}, {18, 4}, -4, 5},
            {0.37f, {-49, -45}, {31, 5}, 9, -4},
            {0.55f, {-58, -50}, {33, 7}, 12, -5},
            {0.72f, {-43, -33}, {29, 4}, 4, 1},
            {0.90f, {-65, -49}, {35, 8}, 13, -3},
            {1.13f, {-44, -32}, {30, 4}, 4, 1},
            {1.34f, {-65, -49}, {35, 8}, 13, -3},
            {1.72f, {-61, -46}, {33, 7}, 10, -2},
            {1.94f, {-43, -34}, {30, 4}, 4, 1},
            {2.16f, {-65, -48}, {35, 8}, 13, -3},
            {2.47f, {-58, -45}, {32, 6}, 9, -2},
            {2.84f, {-30, -10}, {22, 4}, 3, 2},
            {3.18f, {-15, 0}, {15, 0}, 0, 0},
        };
        static constexpr GestureFrame clap[] = {
            {0.00f, {-15, 0}, {15, 0}, 0, 0},
            {0.24f, {-45, -1}, {45, -1}, 0, -2},
            {0.33f, {-13, -6}, {13, -6}, 0, 3},
            {0.44f, {-13, -6}, {13, -6}, 0, 3},
            {0.61f, {-45, -1}, {45, -1}, 0, -2},
            {0.64f, {-45, -1}, {45, -1}, 0, -2},
            {0.95f, {-15, 0}, {15, 0}, 0, 0},
        };
        static constexpr GestureFrame think[] = {
            {0.00f, {-15, 0}, {15, 0}, 0, 0},
            {0.16f, {-20, 3}, {21, 2}, 3, 3},
            {0.40f, {-4, -24}, {18, -7}, -4, -2},
            {0.72f, {-4, -24}, {18, -7}, -9, 1},
            {1.04f, {-5, -23}, {17, -8}, -12, 4},
            {1.74f, {-5, -23}, {17, -8}, -12, 4},
            {2.02f, {-7, -26}, {17, -8}, -8, -2},
            {2.43f, {-7, -26}, {17, -8}, -8, -2},
            {2.84f, {-12, -8}, {16, -3}, -3, 1},
            {3.17f, {-15, 0}, {15, 0}, 0, 0},
        };
        static constexpr GestureFrame attention[] = {
            {0.00f, {-15, 0}, {15, 0}, 0, 0},
            {0.13f, {-18, 4}, {18, 4}, 0, 5},
            {0.28f, {-39, -9}, {39, -9}, 0, -7},
            {0.42f, {-38, -8}, {38, -8}, 0, -6},
            {0.57f, {-32, 18}, {32, 18}, 0, -1},
            {0.74f, {-32, 15}, {32, 15}, 0, -3},
            {2.28f, {-32, 15}, {32, 15}, 0, -3},
            {2.54f, {-30, 13}, {30, 13}, 2, 1},
            {2.98f, {-15, 0}, {15, 0}, 0, 0},
        };
        static constexpr GestureFrame boxing[] = {
            {0.00f, {-15, 0}, {15, 0}, 0, 0, 0},
            {0.24f, {-18, -12}, {18, -12}, 0, 1, 0},
            {0.32f, {-32, -26}, {15, -10}, 9, -4, -1},
            {0.40f, {-32, -26}, {15, -10}, 9, -4, -1},
            {0.49f, {-18, -12}, {18, -12}, 0, 1, 0},
            {0.61f, {-15, -10}, {32, -26}, -9, -4, 1},
            {0.69f, {-15, -10}, {32, -26}, -9, -4, 1},
            {0.82f, {-18, -12}, {18, -12}, 0, 1, 0},
            {1.05f, {-15, 0}, {15, 0}, 0, 0, 0},
        };
        struct Clip { const GestureFrame* frames; size_t count; };
        static constexpr Clip clips[] = {
            {wave, std::size(wave)}, {clap, std::size(clap)},
            {think, std::size(think)}, {attention, std::size(attention)}, {boxing, std::size(boxing)}
        };
        static_assert(std::size(clips) == DopeyGestureCount);
        const auto& clip = clips[gesture];
        if ((gesture == 1 || gesture == 4) && t >= 0.24f) {
            const float period = gesture == 1 ? 0.40f : 0.58f;
            const int repeats = gesture == 1 ? 7 : 5;
            const float age = t - 0.24f;
            t = age < period * repeats ? 0.24f + std::fmod(age, period) : t - period * (repeats - 1);
        }
        size_t next = 1;
        while (next + 1 < clip.count && t > clip.frames[next].time) ++next;
        const auto& a = clip.frames[next-1];
        const auto& b = clip.frames[next];
        float mix = ease((t-a.time)/(b.time-a.time));
        auto blend = [mix](float start, float end) { return start + (end-start)*mix; };
        float x = SeatAnchor.x + bodyShiftX.value, y = 184 + breathingOffset();
        leftPaw.setTarget({x + blend(a.left.x,b.left.x), y + blend(a.left.y,b.left.y)});
        rightPaw.setTarget({x + blend(a.right.x,b.right.x), y + blend(a.right.y,b.right.y)});
        punchReach.target = blend(a.reach,b.reach);
        return {blend(a.rollDegrees,b.rollDegrees) * 0.017453293f, blend(a.headDrop,b.headDrop)};
    }

    float breathPhase_ = 0.0f;

    void flattenEars() {
        airplaneUntil_ = time + 0.65f;
        annoyedUntil_ = time + 2.4f;
        petHeadIntensity = petBodyIntensity = 0.0f;
    }

    void clearDeskPose() {
        penDown = false;
        latestTabletKey = -1;
        for (auto& key : tabletKeys) key.held = false;
        mouseOffset = Spring2D{};
        mousePressLeft = mousePressRight = Spring1D{};
        keyGlow.clear();
        recentLeftKey_ = recentRightKey_ = PhysicalKey::None;
        recentFootKey_ = recentTailKey_ = PhysicalKey::None;
        typingTaps_.clear();
        hasLastTypedPoint_ = false;
        huntIntensity.target = 0.0f;
        petHeadIntensity = petBodyIntensity = 0.0f;
        floatingKeycaps.clear();
    }

    Spring1D earAngles_[2]{Spring1D(0.22f), Spring1D(0.22f)};
    Spring1D earFlick_[2];
    float airplaneUntil_ = -1.0f, annoyedUntil_ = -1.0f;
    float lastEarTouch_ = -10.0f, lastShake_ = -10.0f;
    float nextBlinkTime_ = 3.2f;
    float blinkProgress_ = 0.0f;
    bool isBlinking_ = false;
    float blinkTimer_ = 0.0f;

    float petStrokeAccum_ = 0.0f;
    double lastPetTime_ = 0.0;
    bool isCurrentlyPetting_ = false;
    float petSparkleCooldown_ = 0.0f;
    float sleepZCooldown_ = 0.0f;

    PhysicalKey recentLeftKey_ = PhysicalKey::None;
    double recentLeftTime_ = 0.0;
    PhysicalKey recentRightKey_ = PhysicalKey::None;
    double recentRightTime_ = 0.0;
    bool hasLastTypedPoint_ = false;
    Pt lastTypedPoint_ = { 184.0f, 260.0f };

    int badgeCascade_ = 0;
    double lastBadgeTime_ = 0.0;

    static float randRange(float a, float b) {
        static thread_local std::mt19937 rng{ std::random_device{}() };
        std::uniform_real_distribution<float> dist(a, b);
        return dist(rng);
    }

    void spawnFloatingKeycap(const std::wstring& label, Pt pt, double now, bool mouse = false) {
        if (label.empty()) return;
        if (now - lastBadgeTime_ < 0.38) badgeCascade_ = (badgeCascade_ + 1) % 6;
        else badgeCascade_ = 0;
        lastBadgeTime_ = now;

        static const float spread[6] = { -10.0f, 14.0f, -22.0f, 26.0f, 2.0f, 36.0f };
        float dx = spread[badgeCascade_] + randRange(-3.0f, 3.0f);
        float startX = std::clamp(pt.x + dx * 0.45f, 55.0f, 315.0f);
        float startY = pt.y - 26.0f - (float)(badgeCascade_ % 2) * 8.0f;

        floatingKeycaps.push_back({
            label,
            { startX, startY },
            { dx * 0.65f, -36.0f - randRange(0.0f, 14.0f) },
            0.0f, 1.25f, randRange(-0.07f, 0.07f), mouse
        });
        if (floatingKeycaps.size() > 16) {
            floatingKeycaps.erase(floatingKeycaps.begin(), floatingKeycaps.begin() + (floatingKeycaps.size() - 16));
        }
    }
};
