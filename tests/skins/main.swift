import AppKit
import CoreGraphics
final class RenderSettings {
 static let shared = RenderSettings()
 var coatTheme = CatCoatTheme.classicBlack
 var eyeTheme = EyeColorTheme.neonChartreuse
 var deskMode = DeskMode.keyboard
 var activeKeyboardTheme: KeyboardTheme { coatTheme == .dopeyCat ? .dopeyBlue : keyboardTheme }
 var keyboardTheme = KeyboardTheme.classicMilk
 let showKeyBadges = false
 let showKeyLegends = false
}
let output = URL(fileURLWithPath: CommandLine.arguments[1])
try! FileManager.default.createDirectory(at:output,withIntermediateDirectories:true)
let noInput = ScriptedFrameInput(now:100,activeKeys:[],orderedKeys:[],mouseScreenPos:CGPoint(x:100,y:120),mouseVelocity:.zero,
 leftMouseDown:false,rightMouseDown:false,lastMouseMoveTime:0,lastMouseClickTime:0,lastKeyActivityTime:0)
func frame(_ coat: CatCoatTheme,_ eye:EyeColorTheme,_ state:Int,_ legacy:Bool = false,_ pose:Int = 0)->CGContext {
 let p=CatPhysics()
 switch state {
 case 1: p.headYaw.value = -1; p.headPitch.value = -0.65; p.headTilt.value = -0.13
 case 2: p.headYaw.value = 1; p.headPitch.value = 0.65; p.headTilt.value = 0.13
 case 3:
  p.leftPaw.x.value=78;p.leftPaw.y.value=252;p.leftPawOnMouse=true
  p.rightPaw.x.value=240;p.rightPaw.y.value=268;p.rightPawTyping=true
  p.hindFootActive.value=1;p.hindFoot.x.value=164;p.hindFoot.y.value=270
  p.bodyTilt.value=0.12;p.bodySquash.value=0.90;p.tailPhase=2
 case 8,9:
  p.headYaw.value = -0.65;p.headPitch.value = 0.2;p.headTilt.value = -0.08
  if pose > 0 {
   p.headYaw.value = pose % 2 == 0 ? -1 : 1
   p.headPitch.value = pose % 4 < 2 ? -1 : 1
   p.headTilt.value = pose % 2 == 0 ? -0.18 : 0.18
   p.bodyTilt.value = pose % 2 == 0 ? -0.15 : 0.15
   p.bodySquash.value = pose % 4 < 2 ? 0.85 : 1.08
   p.headOffsetY.value = 14
  }
  if state == 8 {
   p.leftPaw.x.value=78;p.leftPaw.y.value=252;p.leftPawOnMouse=true
   if pose > 3 {p.rightPaw.x.value=240;p.rightPaw.y.value=262;p.rightPawTyping=true}
  }
 case 4:p.sleepiness=1;p.earFold.value=0.25
 case 5:p.petHeadIntensity=0.8;p.earFold.value=0.6
 case 6:p.petBodyIntensity=0.8
 case 7:p.huntIntensity.value=1;p.pupilScale.value=1.12;p.eyeGaze.x.value=0.7;p.eyeGaze.y.value = -0.4
 case 10: p.turn = 1
 case 11:
  p.tailImpatience = 1
  p.tailSlapTime = 0.32
 case 12:
  p.offerTreat()
  p.treatAge = 0.65
  p.clickBowl(take: true)
  p.time = 0.77
  p.turn = 0.25
 case 13:p.outfit = .santaHat
 case 14:p.outfit = .santaHat;p.turn = 1
 case 15:p.outfit = .redScarf
 case 16,17,18,19:
  p.idleMotions.start([IdleMotion.yawn,.stretch,.groom,.chase][state-16],now:0,requested:true)
  for _ in 0..<120 {p.step(dt:1.0/60,windowFrameInScreen:CGRect(x:0,y:0,width:360,height:320),scripted:noInput)}
 default:break
 }
 let s=RenderSettings.shared;s.coatTheme=coat;s.eyeTheme=eye
 let ctx=CGContext(data:nil,width:720,height:640,bitsPerComponent:8,bytesPerRow:720*4,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
 ctx.translateBy(x:0,y:640);ctx.scaleBy(x:2,y:-2)
 if legacy {LegacyRenderer.draw(in:ctx,physics:p,showPermissionPill:false)} else {CurrentRenderer.draw(in:ctx,physics:p,showPermissionPill:false)}
 return ctx
}
func pixels(_ c:CGContext)->[UInt8] {Array(UnsafeBufferPointer(start:c.data!.assumingMemoryBound(to:UInt8.self),count:720*640*4))}
func save(_ c:CGContext,_ name:String){let rep=NSBitmapImageRep(cgImage:c.makeImage()!);try! rep.representation(using:.png,properties:[:])!.write(to:output.appendingPathComponent(name))}
var n=0
let catRegionBytes = 720 * 460 * 4 // Cat silhouette/head/body above the keyboard (y < 230pt)
for coat in [CatCoatTheme.classicBlack,.siamese,.shorthair] {
 for eye in [EyeColorTheme.neonChartreuse,.siameseBlue,.warmAmber,.iceCyan] {
  for state in [0,1,2,4,5,6,7] {
   let cur = pixels(frame(coat,eye,state))
   let old = pixels(frame(coat,eye,state,true))
   precondition(cur[..<catRegionBytes] == old[..<catRegionBytes],"Existing skin appearance changed: \(coat), \(eye), \(state)");n+=1
  }
 }
}
for (name,coat) in [("shorthair",CatCoatTheme.shorthair),("orangeWhite",.orangeWhite),("orca",.orcaCat)] {
 for state in 0..<8 {
  let c=frame(coat,.referenceHazel,state)
  precondition(pixels(c).filter{$0 != 0}.count>10000,"Empty action render")
  save(c,"\(name)-\(state).png")
 }
}
for (name,coat) in [("black",CatCoatTheme.classicBlack),("siamese",.siamese)] {save(frame(coat,coat == .siamese ? .siameseBlue : .neonChartreuse,0),name+".png")}
save(frame(.shorthair,.softAmber,0),"shorthair-amber.png")
print("PASS: \(n) legacy skin/eye/action frames stayed pixel-identical; rendered coat and action poses.")

for (name,coat) in [("shorthair",CatCoatTheme.shorthair),("orangeWhite",.orangeWhite)] {
 save(frame(coat,.softAmber,8),name+"-shoulder-after.png")
 save(frame(coat,.softAmber,8,true),name+"-shoulder-before.png")
}

var oldFaceChanges = 0
for coat in CatCoatTheme.allCases {
 let active = pixels(frame(coat,.softAmber,8)), idle = pixels(frame(coat,.softAmber,9))
 let oldActive = pixels(frame(coat,.softAmber,8,true)), oldIdle = pixels(frame(coat,.softAmber,9,true))
 for y in 160..<342 {
  for x in 240..<490 {
   let i=(y*720+x)*4
   precondition(Array(active[i..<i+4]) == Array(idle[i..<i+4]),"Reaching arm changes face pixels: \(coat)")
   if Array(oldActive[i..<i+4]) != Array(oldIdle[i..<i+4]) {oldFaceChanges += 1}
  }
 }
}
precondition(oldFaceChanges > 0,"Shoulder fixture did not reproduce the old intrusion")
print("PASS: reaching arms leave the face unchanged across all skins; old fixture contaminated \(oldFaceChanges) pixels")

for coat in CatCoatTheme.allCases {
 for pose in 1...8 {
  let active=pixels(frame(coat,.referenceHazel,8,false,pose)),idle=pixels(frame(coat,.referenceHazel,9,false,pose))
  let yaw:CGFloat=pose % 2 == 0 ? -1 : 1, tilt:CGFloat=pose % 2 == 0 ? -0.15 : 0.15
  let pitch:CGFloat=pose % 4 < 2 ? -1 : 1
  let cx=184+tilt*36+yaw*7.5,cy=126+14+pitch*4.8
  for y in Int((cy-35)*2)..<Int((cy+40)*2) {
   for x in Int((cx-52)*2)..<Int((cx+52)*2) {
    let i=(y*720+x)*4
    precondition(Array(active[i..<i+4]) == Array(idle[i..<i+4]),"Arm intrudes on turned face: \(coat), pose \(pose)")
   }
  }
 }
}
print("PASS: extreme head and body poses preserve face pixels while working")

let reaction = CatPhysics()
RenderSettings.shared.coatTheme = .orcaCat
let stomach = CGPoint(x: 184, y: 204), keyboard = CGPoint(x: 180, y: 245)
precondition(CurrentRenderer.hitTest(point: stomach, physics: reaction, showPermissionPill: false) == .belly)
precondition(CurrentRenderer.hitTest(point: keyboard, physics: reaction, showPermissionPill: false) == .desk)
reaction.setBellyHovered(true)
precondition(reaction.angry)
reaction.setBellyHovered(false)
precondition(!reaction.angry)
reaction.offerTreat()
reaction.treatAge = 0.65
precondition(CurrentRenderer.hitTest(point: CGPoint(x: 184, y: 246), physics: reaction, showPermissionPill: false) == .bowl)
reaction.clickBowl(take: true)
precondition(reaction.angry && reaction.ignoring && !reaction.bowlVisible && !reaction.canPerform(.treat))
print("PASS: abdomen, desk and bowl interactions")

let front = pixels(frame(.orcaCat, .referenceHazel, 0))
let rear = pixels(frame(.orcaCat, .referenceHazel, 10))
var frontPawPixels = 0
for y in 440..<474 {
 for x in 280..<450 {
  let i = (y * 720 + x) * 4
  if front[i] > 235 && front[i + 1] > 235 && front[i + 2] > 230 { frontPawPixels += 1 }
  precondition(rear[i] <= 235 || rear[i + 1] <= 235 || rear[i + 2] <= 230, "Paw visible in the rear pose")
 }
}
precondition(frontPawPixels > 40, "Paw fixture misses the front paws")
for state in [11, 12] {
 let action = pixels(frame(.orcaCat, .referenceHazel, state))
 var markPixels = 0
 for y in 88..<178 {
  for x in 406..<530 {
   let i = (y * 720 + x) * 4
   if action[i] > 160 && action[i + 1] < 95 && action[i + 2] < 95 { markPixels += 1 }
  }
 }
 precondition(markPixels > 20, "Anger mark missing in pose \(state)")
}
print("PASS: no paws on the rear silhouette; both actions draw the anger mark")

precondition(EyeColorTheme.saved("淡金青绿（参考图）") == .referenceHazel)
for eye in EyeColorTheme.allCases {precondition(EyeColorTheme.saved(eye.rawValue) == eye)}
print("PASS: renamed hazel theme restores both old and current saved settings")

let swatch=CGContext(data:nil,width:1,height:1,bitsPerComponent:8,bytesPerRow:4,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
swatch.setFillColor(NSColor(calibratedRed:216.0/255,green:170.0/255,blue:115.0/255,alpha:1).cgColor)
swatch.fill(CGRect(x:0,y:0,width:1,height:1))
let ginger=Array(UnsafeBufferPointer(start:swatch.data!.assumingMemoryBound(to:UInt8.self),count:4))
for pose in 1...8 {
 let buffer=pixels(frame(.orangeWhite,.referenceHazel,9,false,pose))
 let yaw:CGFloat=pose % 2 == 0 ? -1 : 1,tilt:CGFloat=pose % 2 == 0 ? -0.15 : 0.15
 let pitch:CGFloat=pose % 4 < 2 ? -1 : 1,roll:CGFloat=pose % 2 == 0 ? -0.18 : 0.18
 let cx=184+tilt*36+yaw*7.5,cy=126+14+pitch*4.8
 let x = -yaw*38,y:CGFloat = -8
 let px=Int((cx+x*cos(roll)-y*sin(roll))*2),py=Int((cy+x*sin(roll)+y*cos(roll))*2)
 let offset=(py*720+px)*4
 for channel in 0..<4 {precondition(abs(Int(buffer[offset+channel])-Int(ginger[channel])) <= 2,"Orange-white rear head exposed in pose \(pose)")}
}
print("PASS: orange-white rear head remains orange through left/right, pitch and roll poses")

precondition(!Season.isChristmas(month:11,day:30) && Season.isChristmas(month:12,day:1))
precondition(Season.isChristmas(month:12,day:26) && !Season.isChristmas(month:12,day:27))
func localDate(_ month: Int,_ day: Int,_ hour: Int)->Date {
 Calendar(identifier:.gregorian).date(from:DateComponents(year:2026,month:month,day:day,hour:hour))!
}
precondition(Season.outfit(on:localDate(12,26,23)) == .santaHat && Season.outfit(on:localDate(12,27,0)) == .none)
func redPixels(_ c: CGContext)->Int {
 let p=pixels(c)
 return stride(from:0,to:p.count,by:4).filter {p[$0] > 150 && p[$0+1] < 90 && p[$0+2] < 90 && p[$0+3] == 255}.count
}
for coat in CatCoatTheme.allCases {
 let hat=frame(coat,.referenceHazel,13)
 precondition(redPixels(frame(coat,.referenceHazel,0)) < 80,"Hat without an outfit: \(coat)")
 precondition(redPixels(hat) > 1600,"Santa hat missing: \(coat)")
 save(hat,"santa-\(coat).png")
}
save(frame(.orcaCat,.referenceHazel,14),"santa-rear.png")
print("PASS: Santa hat dates and every coat wearing it")

for (month,day,expected) in [(12,30,false),(12,31,true)] {
 precondition(Season.isNewYear(year:2026,month:month,day:day) == expected)
}
for (year,month,day,expected) in [(2027,1,3,true),(2027,1,4,false),(2027,2,4,false),(2027,2,5,true),
                                  (2027,2,20,true),(2027,2,21,false),(2028,2,9,true),(2028,2,10,false)] {
 precondition(Season.isNewYear(year:year,month:month,day:day) == expected,"\(year)-\(month)-\(day)")
}
precondition(Season.isLateNight(hour:23) && Season.isLateNight(hour:4) && !Season.isLateNight(hour:5) && !Season.isLateNight(hour:22))
for coat in CatCoatTheme.allCases {
 let scarf=frame(coat,.referenceHazel,15)
 precondition(redPixels(scarf) > 1600,"Red scarf missing: \(coat)")
 save(scarf,"scarf-\(coat).png")
 for state in 16...19 {
  let motion=frame(coat,.referenceHazel,state)
  precondition(pixels(motion) != pixels(frame(coat,.referenceHazel,0)),"Idle motion not drawn: \(coat), \(state)")
  save(motion,"idle-\(coat)-\(state).png")
 }
}
do {
 var motions=IdleMotions(), now=0.0, started=0, last=IdleMotion.none
 for _ in 0..<3600 {
  let before=motions.current
  motions.step(dt:1.0/60,now:now,awake:true,idle:true,interrupted:false,mayUsePaws:true,pointerNear:true,sleepy:false,roll:0.4,delay:0.5)
  now += 1.0/60
  if before == .none && motions.current != .none {
   precondition(motions.current != last,"The same idle motion played twice in a row")
   last=motions.current;started += 1
  }
 }
 precondition((4...8).contains(started),"Unexpected number of idle motions: \(started)")
}
let stretching=CatPhysics()
RenderSettings.shared.coatTheme = .orcaCat
precondition(stretching.startStretch())
for _ in 0..<100 {stretching.step(dt:1.0/60,windowFrameInScreen:CGRect(x:0,y:0,width:360,height:320),scripted:noInput)}
precondition(stretching.leftPaw.point.y < 110 && stretching.rightPaw.point.y < 110,"A stretch should raise both paws")
stretching.sleep()
precondition(!stretching.startStretch(),"A sleeping cat should not stretch")
print("PASS: New Year dates, scarf, idle motions and stretch")

for outfit in [Season.Outfit.santaHat,.redScarf] {
 let cat=CatPhysics()
 cat.outfit=outfit
 cat.quietCompanion=true
 var window=CGRect(x:0,y:0,width:360,height:320)
 func run(_ frames:Int) {for _ in 0..<frames {cat.step(dt:1.0/60,windowFrameInScreen:window,scripted:noInput)}}
 run(180)
 precondition(abs(cat.dangle.offset.x) < 1,"Clothes should hang still on a still cat")
 for _ in 0..<20 {window.origin.x += 25;window.origin.y += 10;run(1)}
 precondition(cat.dangle.offset.x < -12 && cat.dangle.offset.y > 3,"Clothes should trail behind a dragged cat")
 var furthest:CGFloat=0
 for _ in 0..<60 {run(1);furthest=max(furthest,cat.dangle.offset.x)}
 precondition(furthest > 6 && furthest < 22,"Clothes should swing past their rest when the cat stops")
 run(180)
 precondition(abs(cat.dangle.offset.x) < 1,"Clothes should settle again")
}
print("PASS: the hat's pompom and the scarf's end swing and settle")
