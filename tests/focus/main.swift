import AppKit

// Same timing cases as tests/focus/timer_checks.hpp, plus the macOS companion and its overlay.
let output = URL(fileURLWithPath: CommandLine.arguments[1])
try! FileManager.default.createDirectory(at: output, withIntermediateDirectories: true)

func run(_ timer: inout FocusTimer, _ settings: FocusSettings, _ now: inout TimeInterval,
         _ seconds: TimeInterval, idle: TimeInterval) -> FocusEvent? {
    var last: FocusEvent?
    let end = now + seconds
    while now < end {
        now += 1
        if let event = timer.tick(settings, now: now, idle: idle) { last = event }
    }
    return last
}

do {
    var s = FocusSettings(), t = FocusTimer(), now: TimeInterval = 1000
    s.drinkMinutes = 30; s.sitMinutes = 30; s.focusMinutes = 45
    _ = t.tick(s, now: now, idle: 0)
    t.start(s, now: now)
    precondition(run(&t, s, &now, 44 * 60, idle: 0) == nil, "Reminders should not interrupt a focus session")
    precondition(t.minutesLeft == 1, "One minute should be left")
    precondition(run(&t, s, &now, 60, idle: 0) == .focusDone(drink: true), "The break should carry the held drink reminder")
    precondition(t.phase == .rest, "A break should follow the session")
    precondition(run(&t, s, &now, 5 * 60, idle: 0) == .breakDone, "The break should end on time")
    precondition(run(&t, s, &now, 60, idle: 70) == nil && t.phase == .ready, "The next round should wait for input")
    precondition(run(&t, s, &now, 1, idle: 0) == .focusStarted, "Input should start the next round")
    t.stop()
    precondition(t.phase == .off && t.remaining == 0, "Stopping should clear the session")
}
do {
    let s = FocusSettings()
    var t = FocusTimer(), now: TimeInterval = 0
    _ = t.tick(s, now: now, idle: 0)
    t.start(s, now: now)
    t.togglePause()
    _ = run(&t, s, &now, 600, idle: 0)
    precondition(t.minutesLeft == 25, "A paused session should not count down")
    t.togglePause()
    now += 3600
    precondition(t.tick(s, now: now, idle: 0) == nil && t.minutesLeft == 25, "Time asleep should not count as focus")
    _ = run(&t, s, &now, 25 * 60, idle: 0)
    precondition(t.phase == .rest, "The session should finish")
    now += 3600
    precondition(t.tick(s, now: now, idle: 3600) == .breakDone, "Time asleep should count as rest")
    precondition(run(&t, s, &now, 601, idle: 4300) == .expired && t.phase == .off, "An unattended session should end")
}
do {
    var s = FocusSettings(), t = FocusTimer(), now: TimeInterval = 0
    s.sitMinutes = 60
    _ = t.tick(s, now: now, idle: 0)
    _ = run(&t, s, &now, 50 * 60, idle: 0)
    _ = run(&t, s, &now, 10, idle: 301) // got up for five minutes
    precondition(run(&t, s, &now, 50 * 60, idle: 0) == nil, "Getting up should restart the sitting time")
    precondition(run(&t, s, &now, 10 * 60, idle: 0) == .remind(drink: false, sit: true), "Sitting for an hour should remind")
    s.sitMinutes = 0; s.drinkMinutes = 30
    t.restartDrink()
    precondition(run(&t, s, &now, 31 * 60, idle: 120) == nil, "Reminders should wait until someone is there")
    precondition(run(&t, s, &now, 1, idle: 0) == .remind(drink: true, sit: false), "The waiting reminder should show on return")
}

let suite = "SachiCat.FocusCheck"
let defaults = UserDefaults(suiteName: suite)!
defaults.removePersistentDomain(forName: suite)
defaults.set(0, forKey: "KuroCat.FocusSound")
let physics = CatPhysics()
let companion = FocusCompanion(physics: physics, defaults: defaults)

func render(_ name: String, at now: TimeInterval) -> Int {
    let ctx = CGContext(data: nil, width: 720, height: 640, bitsPerComponent: 8, bytesPerRow: 720 * 4,
                        space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    ctx.translateBy(x: 0, y: 640); ctx.scaleBy(x: 2, y: -2)
    companion.draw(in: ctx, theme: UiTheme.forOutfit(physics.outfit), now: now)
    let pixels = UnsafeBufferPointer(start: ctx.data!.assumingMemoryBound(to: UInt8.self), count: 720 * 640 * 4)
    let painted = stride(from: 3, to: pixels.count, by: 4).filter { pixels[$0] != 0 }
    precondition(painted.allSatisfy { $0 / (720 * 4) <= 144 }, "The overlay should stay above the cat")
    ctx.clear(CGRect(x: 0, y: 0, width: 360, height: 320))
    CatRenderer.draw(in: ctx, physics: physics, showPermissionPill: false)
    companion.draw(in: ctx, theme: UiTheme.forOutfit(physics.outfit), now: now)
    let png = NSBitmapImageRep(cgImage: ctx.makeImage()!).representation(using: .png, properties: [:])!
    try! png.write(to: output.appendingPathComponent("focus-\(name).png"))
    return painted.count
}

var now = FocusCompanion.clock()
precondition(render("off", at: now) == 0, "Nothing should be drawn without a session")
companion.toggleSession()
precondition(physics.quietCompanion, "The cat should keep quiet during a session")
precondition(render("start", at: now + 1) > 0, "The start bubble should show")
precondition(render("countdown", at: now + 8) > 0, "The countdown should show")
let start = now
while companion.timer.phase == .focus && now < start + 3600 { now += 1; companion.update(now: now, idle: 0) }
precondition(companion.timer.phase == .rest && !physics.quietCompanion, "The break should start")
precondition(companion.roundsToday == 1 && companion.minutesToday == 25, "The finished round should be recorded")
precondition(render("done", at: now + 1) > 0, "The break bubble should show")
for _ in 0..<8 { now += 1; companion.update(now: now, idle: 0) }
precondition(physics.sleeping, "The cat should nap during the break")
precondition(render("break", at: now + 30) > 0, "The break countdown should show")
while companion.timer.phase == .rest && now < start + 7200 { now += 1; companion.update(now: now, idle: 0) }
precondition(!physics.sleeping, "The cat should wake when the break ends")
precondition(render("ready", at: now + 1) > 0, "The end of the break should show")
defaults.removePersistentDomain(forName: suite)
print("PASS: focus timer rules and overlay")
