# 🐱 SachiCat — 全状态键盘鼠标桌面萌猫 (macOS / Windows / Linux / 统信 UOS)

<p align="center">
  <b>简体中文</b> | <a href="README.en.md">English</a>
</p>

> **macOS 版说明**　GitHub Actions 多次排队超时，未能分配到 Mac 构建机，因此暂停 macOS 自动构建。v2.11 之后的版本未经 macOS 构建测试。

## 功能一览

<p align="center">
  <img src="assets/new_features.png" alt="SachiCat 新功能一览：专注陪伴、好感与成就、打字日报、节日装扮、待机小动作、新菜单、猫猫鼠标指针（仅 Windows）" width="720">
</p>

<p align="center">
  <a href="assets/existing_features.png"><img src="assets/existing_features.png" alt="SachiCat 已有功能一览：听音乐、摸头和抢饭的反应、手速彩蛋、数位板和街机模式、捕猎模式、直播采集、六款皮肤" width="49%"></a>
  <a href="assets/dopey_cat.png"><img src="assets/dopey_cat.png" alt="呆猫专属：翻滚、五种招式、够光标、吃团子、扔大桶、躺平睡觉。本图为《怪物猎人》同人创作，非官方作品" width="49%"></a>
</p>

## 虎鲸猫皮肤（Windows / macOS）

这个分支加入了黑白燕尾服配色的「虎鲸猫」皮肤，Windows 版和 macOS 版都有，外观和功能保持一致。首次运行默认显示虎鲸猫。右键小猫（macOS 为菜单栏图标），打开「装扮」，即可在虎鲸猫和原版皮肤之间切换。

桌宠下方的图标栏有五个按钮：喂零食、睡觉/唤醒（同一个按钮，猫睡着时变成唤醒）、听音乐、切换模式、隐藏控件。鼠标悬停会显示图标名称，开启中的功能下方有一条短线。「双击猫头唤醒」、按键气泡和鼠标气泡的开关在右键菜单的「互动和气泡」里。隐藏控件后，右键小猫或托盘头像，在「窗口和直播」里打开「显示控件」即可恢复。

每年 12 月 1 日到 26 日（按电脑本地时间），小猫会戴上圣诞帽，图标栏、气泡和右键菜单也会换成圣诞配色，27 日零点自动换回来。12 月 31 日到 1 月 3 日，以及除夕到元宵节，它会围上红围巾。猫转头或被拖动时，帽尖的毛球和围巾下摆会跟着甩动，再慢慢停下。右键菜单「装扮」里的「节日装扮」可以关掉这些装扮。

没人操作键鼠时，小猫会自己舔毛、伸懒腰、打哈欠，光标在附近时还会伏低身子扑光标；一有操作就停下。晚上 11 点到早上 5 点它会犯困，眼皮发沉、一下一下点头。呆猫保留它自己的待机动作，街机模式下不会出现这些小动作。

打字、摸猫和喂零食都会涨好感度，还会解锁 12 个成就和 6 件小配饰（小铃铛、领结、蝴蝶结、小鱼干发夹、花环、小皇冠），在右键菜单的「小配饰」里换上。节日装扮出现时会先穿节日的。「打字日报」会把当天或这一周的统计画成一张卡片，可以复制或保存成图片。

Windows 版可以把鼠标指针也换成猫：在右键菜单里打开「猫猫鼠标指针（跟随皮肤）」，默认关闭。六款皮肤各有一套 14 个指针，换皮肤或瞳色时跟着换，大小按 Windows 里设置的指针大小来。它不修改你原来的指针设置，关掉开关或退出 SachiCat 就会还原。打开时任务管理器里会多一个 SachiCat 进程，它只负责在程序崩溃或被强制结束时把指针换回来。macOS 不允许应用更换全局指针，所以 Mac 版没有这项。

点击耳机图标后，虎鲸猫会戴上耳机。默认输出设备有声音时，它会闭眼跟拍，安静时会睁眼。再次点击耳机或选择另一个可用的控件，猫就会摘下耳机。声音只在本机实时分析。

右键菜单里的「专注陪伴」是一个番茄钟：开始后猫咪安静陪着，到点伸个懒腰叫你休息，再自己打个盹；休息结束后动动键盘或鼠标就进入下一轮。喝水提醒和久坐提醒也在这里打开，默认关闭，专注期间不会打断你，等到休息时再说。

键盘字符只在按键被按下、发光时显示，平时键盘保持干净。

猫咪没人操作时会自动降低刷新率（有输入时 60fps，空闲 30fps，睡着 15fps），减少 CPU 和电量占用。

### 各平台功能

| 功能 | Windows | macOS | Linux / UOS |
| :--- | :---: | :---: | :---: |
| 经典小黑猫 / 暹罗 / 美短 / 橘白 | ✓ | ✓ | ✓ |
| 虎鲸猫、呆猫 | ✓ | ✓ | — |
| 图标栏、听音乐、数位板与街机模式 | ✓ | ✓ | — |
| 专注陪伴（番茄钟、喝水和久坐提醒） | ✓ | ✓ | — |
| 直播采集（透明 / 绿幕） | ✓ | ✓ | — |
| 好感度、成就、小配饰、打字日报 | ✓ | ✓ | — |
| 猫猫鼠标指针 | ✓ | — | — |

在自动模式下，进入 Blender、Krita 或 Photoshop 等受支持的绘画软件时，虎鲸猫会拿起画笔。切到文字输入框时，它会换回键鼠。点击托盘的「检查更新」，默认浏览器会直接打开[SachiCat GitHub 发布页](https://github.com/catopia-meow/SachiCat/releases)。

[下载最新 Windows x64 程序](https://github.com/catopia-meow/SachiCat/releases/latest)

各平台从仓库根目录的 [VERSION](VERSION) 读取版本。发布标签在版本号前加 `v`，例如 `v2.0`、`v2.0.1`。

![虎鲸猫图标栏、键鼠模式和闭眼听音乐](assets/preview_orca_cat_controls.png)

<p align="center">
  <img src="assets/demo_typing.gif" width="265" alt="敲键盘打字"/>
  <img src="assets/demo_hunting.gif" width="265" alt="快速晃鼠标捕猎大圆眼"/>
  <img src="assets/demo_combo.gif" width="265" alt="边打字边拖鼠标 + 3键用脚按"/>
</p>

<p align="center">
  <b>超轻量级原生桌面宠物 · 打字 & 玩游戏全状态硬件级监听 · 2.5D 球面转头 · 捕猎大圆眼 · 六款皮肤自由切换</b><br/>
  Native macOS (Swift + CoreGraphics + IOHIDManager) · Windows (C++17 + GDI+ + Raw Input) · Linux / 统信 UOS (C++17 + GTK3/Cairo + XInput2/evdev)
</p>

---

## ✨ 特性亮点

- **🎮 打字 & 玩游戏全状态接收（真正全键无冲 NKRO）**
  - **macOS**：双层架构 `IOHIDManager`（内核 HID 硬件层）+ `CGEventTap`，不受中英文输入法干扰，完整支持游戏里长按 `WASD`、组合快捷键、单独修饰键（`⌘ / ⇧ / ⌥ / ⌃ / Fn`）、方向键与 `F1–F12`。
  - **Windows**：原生 `Raw Input API (RIDEV_INPUTSINK)` 硬件扫描码监听，打字与 DirectX/Vulkan 游戏内按键、鼠标锁定微动均可全局捕获。
  - **Linux & 统信 UOS**：双层 `XInput2 (XI_RawKeyPress/Motion)` + 内核 `evdev (/dev/input/event*)`，**在统信 UOS / Deepin / Ubuntu X11 桌面下双击即用、免 sudo 即可全局监听打字与游戏按键**；Wayland 下加入 `input` 组即可开启硬件级全状态监听。
- **🌀 2.5D 球面转头 & 真实面向视角**
  - 采用 Live2D 同款球面投影算法，猫头、双耳、双眼与胡须随鼠标光标产生真实的 2.5D 透视转头与视差；键盘与鼠标 180° 朝向小猫摆放，玩游戏时左手键盘、右手鼠标自然不交叉。
- **⚡ 捕猎大圆眼模式**
  - 快速晃动鼠标时，小猫瞳孔从竖瞳逐渐扩张为超大圆润黑瞳 + 白色高光，身子压低伏击、尾巴加快抽动、全程锁敌不眨眼。
- **🐾 丰富交互彩蛋**
  - **3 键同时按「用脚按」**：同时按住 3 个及以上按键时，小猫会翘起后脚踩上第 3 个键！
  - **摸头/摸背互动**：鼠标轻撸猫头会露出惬意闭眼 `— —` 与微光粒子，闲置久了还会打瞌睡冒 `z`。
  - **智能鼠标穿透、开机自启**：透明区域自动穿透不挡操作；玩竞技游戏时可一键开启「完全鼠标穿透（游戏防误触）」，支持一键勾选「开机自动启动」（Windows 注册表 / macOS LaunchAgent / Linux XDG Autostart）。
- **🎨 六款皮肤 & 多配色自由搭配**
  - **猫咪皮肤**：经典小黑猫（原版荧光黄绿瞳）/ 挖煤暹罗猫（暖燕麦奶白 + 2.5D 焦糖面罩 + 巧克力小袜子 + 宝石蓝瞳）/ 美短（银虎斑加白 + 平顶白色额纹）/ 橘白猫（橘色头顶 + 白胸与白手套）/ 虎鲸猫（黑白燕尾服 + 白手套）/ 呆猫（Windows 与 macOS）
  - **键盘配色**：经典奶白暖黄 / 暗夜极客黑 / 复古奶油灰 / 呆猫蓝紫（支持开关键盘字符、按键气泡与鼠标点击气泡）
  - **瞳色与缩放**：6 种瞳色、5 档尺寸缩放（悬停时滚轮或触控板捏合可微调）、今日击键与实时 KPM 统计。

### 原版四款皮肤 6 态预览

| 经典小黑猫 | 挖煤暹罗猫 |
| :---: | :---: |
| <img src="assets/preview_black.jpg" width="420" alt="经典小黑猫预览"/> | <img src="assets/preview_siamese.jpg" width="420" alt="挖煤暹罗猫预览"/> |

| 美短（银虎斑加白） | 橘白猫 |
| :---: | :---: |
| <img src="assets/preview_shorthair.jpg" width="420" alt="美短六态预览"/> | <img src="assets/preview_orangeWhite.jpg" width="420" alt="橘白猫六态预览"/> |

新增皮肤的六态图为应用原生绘制：待机、左上转头、右下转头、捕猎、键鼠与第三只脚、摸头闭眼。图中使用可选瞳色「淡金青绿」；在菜单中先选择皮肤，再在同一页的「瞳色」里选择喜欢的配色。

---

## 📦 下载与运行

Windows 和 Linux／统信 UOS 版可在 **[Releases](../../releases)** 下载。

### 🍎 macOS (Apple Silicon & Intel 通用 · macOS 13+)

> v2.11 通用包未经 Mac 实机测试。如需自行构建，请在 Mac 上进入仓库根目录，运行 `bash build.sh`。

1. 下载 [v2.11 SachiCat-macOS-universal.zip](https://github.com/catopia-meow/SachiCat/releases/tag/v2.11) 解压，将 `SachiCat.app` 拖入「应用程序」打开（常驻顶部菜单栏，不占 Dock）。
2. 首次使用点击小猫底部提示胶囊，前往 **系统设置 → 隐私与安全性 → 输入监控** 勾选 `SachiCat` 后在菜单栏点「重启 SachiCat」即可全局监听打字与游戏按键。
3. 支持在菜单中一键开启 **开机自动启动**；开启「完全鼠标穿透」后，可通过顶部菜单栏小猫图标或 **按住 `⌥ Option` 键直接右键/拖动小猫**。

**直播采集**

- 右键虎鲸猫，选择「窗口和直播 → 透明窗口」。在 OBS 添加「macOS 屏幕采集」，将方式设为窗口采集，并选择 `SachiCat`。如果列表中没有桌宠，开启「显示全屏和隐藏的窗口/应用程序」。
- 如果采集软件没有保留透明背景，选择「窗口和直播 → 绿幕窗口（色度键）」，在采集来源中添加绿色色度键滤镜（`#00FF00`）。

**本地源码编译：**
```bash
chmod +x build.sh
./build.sh
open SachiCat.app
```

### 🪟 Windows (Windows 10 / 11 x64)
1. 下载单文件 `SachiCat-Windows-x64.exe`（约 220 KB，**零外部运行时依赖**），双击即可运行，常驻右下角系统托盘。
2. 右键小猫或左键/右键托盘小猫图标即可切换皮肤、键盘配色、尺寸、**开机自动启动**、游戏防误触穿透模式等。
3. **开启「完全鼠标穿透」后，以下 4 种方式均可随时取消或呼出菜单**：
   - 全局快捷键：**`Ctrl + Alt + Shift + P`** 一键切换/取消穿透；
   - 临时解锁：按住 **`Alt`** 键，再直接右键小猫取消勾选或左键拖动；
   - 系统托盘：点击任务栏右下角 **`^` 隐藏图标区** 中的黑猫图标（左键或右键均可弹出菜单）；
   - 保底方式：**再次双击 `SachiCat.exe`**，会自动取消穿透并直接在鼠标处弹出设置菜单。
   > **游戏里小猫只跟鼠标、不跟键盘？** 这类游戏（及 WeGame 等启动器）以管理员权限运行，Windows 会拦截它的键盘输入。右键小猫，在「系统」里点「以管理员身份重新启动」即可；想一劳永逸可打开「每次都以管理员身份启动」。小猫检测到这种游戏时也会在托盘弹出提示。
   >
   > **进游戏小猫消失？** 小猫会在全屏/无边框游戏切到前台后自动重新置顶，游戏切换分辨率后也会自动回到屏幕内。如果游戏用的是「独占全屏」，任何桌面窗口都无法盖在上面，请在游戏设置里改成「无边框窗口 / 窗口化全屏」。
   >
   > 运行新版程序时，它会接管正在运行的旧版桌宠。

**直播采集**

- 右键小猫，选择「窗口和直播 → 透明背景」，再在 OBS 的「窗口采集」中选中 `SachiCat`，采集方式保持「自动」。OBS 采集的是屏幕外的一只同步小猫，所以桌面上的小猫不会出现黄框。
- 这个开关会记住，不直播时选「关闭」即可。打开时 Alt+Tab 里会多一个 `SachiCat`，关掉它也等于关闭直播采集。
- 如果采集软件没有保留透明背景，选择「窗口和直播 → 绿幕背景（色度键）」，再添加绿色色度键滤镜（`#00FF00`）。桌面上的小猫不会变绿。
- 从 2.10 或更早版本升级后，请在已有的 OBS 窗口采集来源里重新选一次 `SachiCat`。

**本地源码编译（MSVC / MinGW）：**
```bat
cd windows
build.bat
```
或使用 CMake：
```bat
cd windows
cmake -B build && cmake --build build --config Release
```

### 🐧 Linux & 统信 UOS / 银河麒麟 (x86_64 & ARM64)
支持 **Ubuntu 20.04+ / Debian 11+ / Deepin / 统信 UOS（x86_64 & ARM64 飞腾/鲲鹏）/ 银河麒麟 / Arch / Fedora**：

1. **免密码安装（推荐统信 UOS / 银河麒麟，不需要开机密码）**：
   - 下载 `SachiCat-Linux-x86_64.tar.gz`（Intel/AMD/兆芯/海光）或 `SachiCat-Linux-arm64.tar.gz`（飞腾/鲲鹏等 ARM64），解压。
   - 在解压出的文件夹里右键「在终端中打开」，执行 `bash install.sh`。程序只装到当前用户的 `~/.local`，装完自动启动，开始菜单可搜到 **SachiCat**；卸载执行 `bash uninstall.sh`。
   - 压缩包里的 `安装说明.txt` 有麒麟「应用执行控制」、统信「开发者模式」、CPU 架构不匹配等常见问题的处理方法。
2. **`.deb` 安装包（统信 UOS / Deepin / Ubuntu / Debian / 麒麟）**：
   - 双击 `SachiCat-Linux-amd64.deb` / `SachiCat-Linux-arm64.deb` 用软件包安装器安装（系统会要求输入开机密码），或终端执行：
     ```bash
     sudo apt install ./SachiCat-Linux-amd64.deb
     ```
   - 安装包在 Debian 10（glibc 2.28）环境中编译，统信 UOS 20、银河麒麟 V10 等较老的系统也能运行。
   - **麒麟安装失败**：「安全中心」→「应用保护 / 应用执行控制」改为「关闭」或「警告」后再装，或直接用上面的免密码安装。
3. **其他 Linux 发行版（Arch / Fedora 等）**：
   - 解压 tar.gz 后运行 `bash install.sh`，或直接运行 `./sachicat`。
   - 若使用纯 **Wayland** 会话，执行一次 `sudo usermod -aG input $USER` 并重新登录即可启用 `evdev` 内核级全局监听。
4. **电脑变卡？** 默认使用省电自适应帧率（打字/移动鼠标时 30fps、空闲 20fps、睡觉 10fps）；右键小猫可开启「高帧率 60fps」，低配电脑请保持关闭。
5. **龙芯（LoongArch / MIPS）本地源码编译**：
   ```bash
   sudo apt install g++ pkg-config libgtk-3-dev libcairo2-dev libx11-dev libxi-dev
   cd linux && chmod +x build.sh build_deb.sh
   ./build.sh        # 编译可执行文件
   ./build_deb.sh    # 一键打成 .deb 安装包
   ```

---

## 📁 项目结构

```text
KuroCat/
├── Sources/                   # macOS 原生 Swift 源码 (Apple Silicon + Intel 通用)
├── Resources/                 # macOS Info.plist & AppIcon.icns
├── build.sh                   # macOS 一键通用二进制编译脚本
├── windows/                   # Windows 原生 C++17 (Win32 + GDI+ + Raw Input)
├── linux/                     # Linux & 统信 UOS 原生 C++17 (GTK3 + Cairo + XInput2 + evdev)
│   ├── src/                   # KeyMap / InputEngine / CatPhysics / CatRenderer / main.cpp
│   ├── build.sh               # 本地编译脚本
│   └── build_deb.sh           # 一键打包 Debian / 统信 UOS .deb 安装包
└── .github/workflows/build.yml # Windows 和 Linux／统信 UOS 自动发版
```

---

## 🔒 隐私说明

SachiCat 的所有键盘与鼠标硬件信号**仅在本地内存实时驱动桌宠动画与计数**，**绝不记录按键内容、绝不写日志**。

好感度、成就和打字日报**只保存次数**：累计的击键、摸猫和喂零食次数，以及最近 14 天每小时的击键次数、每天的摸猫和喂零食次数和最高手速。程序不会保存按了哪个键。这些数字只存在你的电脑上（Windows 注册表或 macOS 偏好设置），不会上传；只有你自己点「复制图片」或「保存图片」时，才会生成日报图片。

桌宠不会在后台联网查询更新。

## 📄 License

[MIT License](LICENSE)
