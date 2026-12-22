#pragma once
#include <algorithm>

// Focus sessions and the drink / sit reminders. Plain timing rules with no Windows calls, so the
// checks can run anywhere. Sources/FocusTimer.swift follows the same rules; change both together.
namespace focus {

enum class Phase { Off, Focus, Break, Ready };
enum class Event { None, FocusStarted, FocusDone, BreakDone, Expired, Remind };

struct Settings {
    int focusMinutes = 25;
    int breakMinutes = 5;
    int drinkMinutes = 0; // 0 = off
    int sitMinutes = 0;   // 0 = off
    bool sound = true;
    bool showTimer = true;
};

struct Tick {
    Event event = Event::None;
    bool drink = false; // the message should mention water
    bool sit = false;   // the message should mention getting up
};

class Timer {
public:
    static constexpr double SuspendGap = 30.0;    // a longer gap between ticks means the computer slept
    static constexpr double AwaySeconds = 300.0;  // no input for this long counts as having got up
    static constexpr double PresentSeconds = 60.0; // reminders wait until someone is there to see them
    static constexpr double ReadyGrace = 3.0;
    static constexpr double ReadyLimit = 600.0;

    Phase phase() const { return phase_; }
    bool paused() const { return paused_; }
    bool focusing() const { return phase_ == Phase::Focus && !paused_; }
    double remaining() const { return remaining_; }
    /// 1 at the start of a phase, 0 at its end.
    float fraction() const { return length_ > 0.0 ? static_cast<float>(std::clamp(remaining_ / length_, 0.0, 1.0)) : 0.0f; }
    int minutesLeft() const { return static_cast<int>((remaining_ + 59.0) / 60.0); }

    void start(const Settings& settings, double now) { enter(Phase::Focus, settings.focusMinutes * 60.0, now); }
    void stop() { phase_ = Phase::Off; paused_ = false; remaining_ = length_ = 0.0; }
    void togglePause() { if (phase_ == Phase::Focus) paused_ = !paused_; }

    /// `idle` is the number of seconds since the last keyboard or mouse input.
    Tick tick(const Settings& settings, double now, double idle) {
        double elapsed = lastTick_ < 0.0 ? 0.0 : std::max(0.0, now - lastTick_);
        lastTick_ = now;
        const bool suspended = elapsed > SuspendGap;
        const bool away = idle >= AwaySeconds || elapsed >= AwaySeconds;
        const double worked = suspended ? 0.0 : elapsed;

        if (away || phase_ == Phase::Break) sat_ = 0.0;
        else sat_ += worked;
        if (!away) sinceDrink_ += worked;

        switch (phase_) {
            case Phase::Focus:
                if (paused_) break;
                remaining_ -= worked;
                if (remaining_ <= 0.0) {
                    const bool drink = drinkDue(settings);
                    if (drink) sinceDrink_ = 0.0;
                    sat_ = 0.0;
                    enter(Phase::Break, settings.breakMinutes * 60.0, now);
                    return {Event::FocusDone, drink, true};
                }
                return {}; // reminders wait for the break
            case Phase::Break:
                remaining_ -= elapsed; // time with the lid closed is still rest
                if (remaining_ <= 0.0) {
                    enter(Phase::Ready, 0.0, now);
                    return {Event::BreakDone};
                }
                return {};
            case Phase::Ready:
                if (now - idle > phaseStarted_ + ReadyGrace) {
                    start(settings, now);
                    return {Event::FocusStarted};
                }
                if (now - phaseStarted_ >= ReadyLimit) {
                    stop();
                    return {Event::Expired};
                }
                return {};
            case Phase::Off:
                break;
        }

        if (idle >= PresentSeconds) return {};
        const bool drink = drinkDue(settings);
        const bool sit = settings.sitMinutes > 0 && sat_ >= settings.sitMinutes * 60.0;
        if (!drink && !sit) return {};
        if (drink) sinceDrink_ = 0.0;
        if (sit) sat_ = 0.0;
        return {Event::Remind, drink, sit};
    }

    /// Ends the current break early.
    void skipBreak(const Settings& settings, double now) {
        if (phase_ == Phase::Break || phase_ == Phase::Ready) start(settings, now);
    }

    /// Changing an interval starts it again from now.
    void restartDrink() { sinceDrink_ = 0.0; }
    void restartSit() { sat_ = 0.0; }

private:
    bool drinkDue(const Settings& settings) const {
        return settings.drinkMinutes > 0 && sinceDrink_ >= settings.drinkMinutes * 60.0;
    }

    void enter(Phase phase, double seconds, double now) {
        phase_ = phase;
        paused_ = false;
        remaining_ = length_ = seconds;
        phaseStarted_ = now;
    }

    Phase phase_ = Phase::Off;
    bool paused_ = false;
    double remaining_ = 0.0;
    double length_ = 0.0;
    double phaseStarted_ = 0.0;
    double lastTick_ = -1.0;
    double sinceDrink_ = 0.0;
    double sat_ = 0.0;
};

} // namespace focus
