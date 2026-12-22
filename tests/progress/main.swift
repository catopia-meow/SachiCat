import AppKit

// Rules and drawings of the affection, achievement and report pages. Never launches the app or
// changes settings. Keep the rules in step with tests/windows/render_checks.cpp.
var failures = 0
func check(_ condition: Bool, _ message: String) {
    if !condition {
        print("FAIL: \(message)")
        failures += 1
    }
}

let output = URL(fileURLWithPath: CommandLine.arguments[1])
var clock = 0.0
func typeKeys(_ tracker: ProgressTracker, _ day: Int, hour: Int, _ count: Int, gap: Double = 0.5) {
    for _ in 0..<count {
        clock += gap
        tracker.addKey(day: day, hour: hour, at: clock)
    }
}

// Rules
check(DayNumber.serial(year: 1970, month: 1, day: 1) == 0 && DayNumber.serial(year: 2026, month: 12, day: 22) == 20809,
      "Day numbers should count from 1970")
let leap = DayNumber.date(DayNumber.serial(year: 2028, month: 2, day: 29))
check(leap.year == 2028 && leap.month == 2 && leap.day == 29, "Day numbers should convert back to dates")
check(DayNumber.weekday(20809) == 1 && DayNumber.weekStart(20809) == 20808, "December 22, 2026 is a Tuesday")
let local = Calendar(identifier: .gregorian).dateComponents([.year, .month, .day, .hour], from: Date())
check(DayNumber.now() == (DayNumber.serial(year: local.year!, month: local.month!, day: local.day!), local.hour!), "Today should use local time")
check(grouped(0) == "0" && grouped(999) == "999" && grouped(1234567) == "1,234,567", "Counts should be grouped by thousands")

let tracker = ProgressTracker()
tracker.beginDay(20800)
check(tracker.affection == 0 && tracker.level == 1 && tracker.currentStreak == 0, "A new cat starts at level 1")
typeKeys(tracker, 20800, hour: 9, 1000)
check(tracker.affection == 20 && tracker.today.hours[9] == 1000, "1,000 keys earn 10 points on top of the daily 10")
check(tracker.today.peakKpm == 126, "Two keys per second is 21 keys in a ten second window")
tracker.addPets(day: 20800, count: 1000)
for _ in 0..<100 { tracker.addTreat(day: 20800) }
check(tracker.affection == 75, "Pets and treats are capped each day")
tracker.update()
check(tracker.isUnlocked(0) && tracker.owns(.earBow) && tracker.owns(.fishClip), "Reached goals unlock")
check(!tracker.owns(.crown) && !tracker.owns(.bell), "Unreached goals stay locked")
let noticeCount = tracker.notices.count
tracker.update()
check(tracker.notices.count == noticeCount, "Each unlock is announced once")
for day in 20801...20806 { typeKeys(tracker, day, hour: 10, 10) }
check(tracker.currentStreak == 7 && tracker.affection == 75 + 6 * 10, "Seven days in a row make a streak")
tracker.beginDay(20807)
check(tracker.currentStreak == 7, "Today does not break the streak before it is over")
tracker.beginDay(20806)
check(tracker.today.serial == 20807, "Stepping back over midnight stays on the later day")
tracker.beginDay(20808)
check(tracker.currentStreak == 0, "A missed day ends the streak")
typeKeys(tracker, 20808, hour: 10, 1)
check(tracker.currentStreak == 1, "The next active day starts a new streak")
let copy = try! JSONDecoder().decode(ProgressTracker.Counts.self, from: JSONEncoder().encode(tracker.counts))
check(copy.today == tracker.today && copy.history == tracker.counts.history && copy.unlocked == tracker.counts.unlocked, "Counts should survive saving")
tracker.beginDay(20808 + 40)
check(tracker.counts.history.isEmpty, "Days older than two weeks are forgotten")
check(tracker.counts.totalKeys == 1061 && tracker.counts.totalPets == 1000, "Totals outlive the daily counts")
let upgraded = ProgressTracker()
upgraded.beginDay(20809)
upgraded.adoptEarlierCounts(todayKeys: 500, petCount: 60)
check(upgraded.today.keys == 500 && upgraded.counts.totalPets == 60 && upgraded.affection == 75, "Upgrading keeps earlier counts")

// Drawings
func canvas(_ width: Int, _ height: Int, scale: Int, _ draw: (CGContext) -> Void) -> CGContext {
    let ctx = CGContext(data: nil, width: width * scale, height: height * scale, bitsPerComponent: 8, bytesPerRow: width * scale * 4,
                        space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    ctx.setFillColor(ProgressArt.rgb(0xBEC4BE))
    ctx.fill(CGRect(x: 0, y: 0, width: width * scale, height: height * scale))
    ctx.translateBy(x: 0, y: CGFloat(height * scale))
    ctx.scaleBy(x: CGFloat(scale), y: -CGFloat(scale))
    draw(ctx)
    return ctx
}
func pixels(_ ctx: CGContext) -> Data { Data(bytes: ctx.data!, count: ctx.bytesPerRow * ctx.height) }
func save(_ ctx: CGContext, _ name: String) {
    let png = NSBitmapImageRep(cgImage: ctx.makeImage()!).representation(using: .png, properties: [:])!
    try! png.write(to: output.appendingPathComponent(name))
}
func cat(_ accessory: Accessory, _ outfit: Season.Outfit) -> Data {
    let physics = CatPhysics()
    physics.accessory = accessory
    physics.outfit = outfit
    return pixels(canvas(360, 320, scale: 1) { CatRenderer.draw(in: $0, physics: physics, showPermissionPill: false) })
}

let plain = cat(.none, .none), hatOnly = cat(.none, .santaHat)
for accessory in Accessory.allCases where accessory != .none {
    let onNeck = accessory == .bell || accessory == .bowTie
    check(cat(accessory, .none) != plain, "Every accessory should be visible")
    check((cat(accessory, .santaHat) != hatOnly) == onNeck, "The holiday hat replaces head accessories only")
}
save(canvas(6 * 360, 320, scale: 1) { ctx in
    for accessory in Accessory.allCases where accessory != .none {
        let physics = CatPhysics()
        physics.accessory = accessory
        ctx.saveGState()
        ctx.translateBy(x: CGFloat(accessory.rawValue - 1) * 360, y: 0)
        CatRenderer.draw(in: ctx, physics: physics, showPermissionPill: false)
        ctx.restoreGState()
    }
}, "accessories.png")

let busy = ProgressTracker()
for (offset, keys) in [4200, 6100, 0, 8300, 7100, 900, 0, 5200, 9120].enumerated() {
    let day = 20801 + offset
    busy.beginDay(day)
    for i in 0..<keys {
        clock += 0.2
        busy.addKey(day: day, hour: 9 + i * i % 13, at: clock)
    }
    if keys > 0 {
        busy.addPets(day: day, count: 7)
        busy.addTreat(day: day)
    }
    busy.update()
}
let model = CatPhysics()
model.accessory = .bell
for (page, name) in [(ReportCard.Page.day, "report-day.png"), (.week, "report-week.png"), (.achievements, "achievements.png")] {
    let view = ReportView(busy, cat: model, page: page)
    let picture = canvas(440, 618, scale: 2) { view.paint($0) }
    let bytes = [UInt8](pixels(picture))
    let accent = stride(from: 0, to: bytes.count, by: 4).filter { bytes[$0] == 0xC8 && bytes[$0 + 1] == 0xF4 && bytes[$0 + 2] == 0x40 }.count
    check(accent > 2000, "Every page should draw its chart or level bar")
    save(picture, name)
}
model.outfit = .santaHat
let christmas = canvas(440, 618, scale: 2) { ReportView(busy, cat: model, page: .day).paint($0) }
let christmasBytes = [UInt8](pixels(christmas)), row = 124, column = 440 // inside the card, above the title
let offset = (row * 880 + column) * 4
check(Array(christmasBytes[offset..<(offset + 3)]) == [0x14, 0x35, 0x2B], "The card should be pine green at Christmas")
save(christmas, "report-christmas.png")
model.outfit = .none
check(ReportCard.bar(at: CGPoint(x: 25, y: 335), page: .day) == 0 && ReportCard.bar(at: CGPoint(x: 375, y: 335), page: .week) == 6 &&
      ReportCard.bar(at: CGPoint(x: 100, y: 335), page: .achievements) == nil, "Bars should be found under the pointer")
save(canvas(360, 320, scale: 2) { ctx in
    CatRenderer.draw(in: ctx, physics: model, showPermissionPill: false)
    ReportCard.notice(ctx, busy.notices[0], age: 1, theme: .everyday)
}, "notice.png")

if failures > 0 {
    print("\(failures) check(s) failed")
    exit(1)
}
print("PASS: progress rules and report cards")
