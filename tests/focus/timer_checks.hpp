#pragma once
// Timing rules of windows/src/FocusTimer.hpp. tests/focus/main.swift checks the same cases on macOS.
// Expects a CHECK(condition, message) macro.
#include "../../windows/src/FocusTimer.hpp"

static focus::Tick focusRun(focus::Timer& timer, const focus::Settings& settings, double& now, double seconds, double idle) {
    focus::Tick last;
    for (double end = now + seconds; now < end;) {
        now += 1.0;
        const focus::Tick tick = timer.tick(settings, now, idle);
        if (tick.event != focus::Event::None) last = tick;
    }
    return last;
}

static void focusTimerChecks() {
    using namespace focus;
    {
        Settings s;
        s.drinkMinutes = 30;
        s.sitMinutes = 30;
        s.focusMinutes = 45;
        Timer t;
        double now = 1000.0;
        t.tick(s, now, 0.0);
        t.start(s, now);
        CHECK(focusRun(t, s, now, 44 * 60, 0.0).event == Event::None, "Reminders should not interrupt a focus session");
        CHECK(t.minutesLeft() == 1, "One minute should be left");
        const Tick done = focusRun(t, s, now, 60, 0.0);
        CHECK(done.event == Event::FocusDone && done.drink, "The break should carry the held drink reminder");
        CHECK(t.phase() == Phase::Break, "A break should follow the session");
        CHECK(focusRun(t, s, now, 5 * 60, 0.0).event == Event::BreakDone, "The break should end on time");
        CHECK(focusRun(t, s, now, 60, 60.0 + 10.0).event == Event::None && t.phase() == Phase::Ready,
              "The next round should wait for input");
        CHECK(focusRun(t, s, now, 1, 0.0).event == Event::FocusStarted, "Input should start the next round");
        t.stop();
        CHECK(t.phase() == Phase::Off && t.remaining() == 0.0, "Stopping should clear the session");
    }
    {
        Settings s;
        Timer t;
        double now = 0.0;
        t.tick(s, now, 0.0);
        t.start(s, now);
        t.togglePause();
        focusRun(t, s, now, 600, 0.0);
        CHECK(t.minutesLeft() == 25, "A paused session should not count down");
        t.togglePause();
        now += 3600.0;
        CHECK(t.tick(s, now, 0.0).event == Event::None && t.minutesLeft() == 25, "Time asleep should not count as focus");
        focusRun(t, s, now, 25 * 60, 0.0);
        CHECK(t.phase() == Phase::Break, "The session should finish");
        now += 3600.0;
        CHECK(t.tick(s, now, 3600.0).event == Event::BreakDone, "Time asleep should count as rest");
        CHECK(focusRun(t, s, now, 601, 4300.0).event == Event::Expired && t.phase() == Phase::Off,
              "An unattended session should end");
    }
    {
        Settings s;
        s.sitMinutes = 60;
        Timer t;
        double now = 0.0;
        t.tick(s, now, 0.0);
        focusRun(t, s, now, 50 * 60, 0.0);
        focusRun(t, s, now, 10, 301.0); // got up for five minutes
        CHECK(focusRun(t, s, now, 50 * 60, 0.0).event == Event::None, "Getting up should restart the sitting time");
        const Tick sit = focusRun(t, s, now, 10 * 60, 0.0);
        CHECK(sit.event == Event::Remind && sit.sit && !sit.drink, "Sitting for an hour should remind");
        s.sitMinutes = 0;
        s.drinkMinutes = 30;
        t.restartDrink();
        CHECK(focusRun(t, s, now, 31 * 60, 120.0).event == Event::None, "Reminders should wait until someone is there");
        CHECK(focusRun(t, s, now, 1, 0.0).drink, "The waiting reminder should show on return");
    }
}
