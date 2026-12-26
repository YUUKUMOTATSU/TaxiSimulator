# 虚幻引擎 5.8 版：银座、千叶美滨区

一辆可以开的 JPN TAXI，两个真实片区，白天、傍晚、夜晚和下雨。

| 片区 | 范围 | 运价 |
|---|---|---|
| 银座 `ginza` | 中央通，四丁目十字路口前后约 660 米 | 东京 23 区 |
| 千叶美滨区 `mihama` | 幕张新都心的国际大通约 1.3 公里：展览馆、海滨幕张站、商务塔楼群 | 千叶 |

建筑位置、轮廓、楼层数来自 OpenStreetMap；外观、招牌、车辆由 `tools/ginza` 和 `tools/mihama` 生成。

## 在 Windows 上搭建

最省事的办法：打开 PowerShell，粘贴这一行。它会装好 Git、Visual Studio 2026（含虚幻需要的组件）和 Epic Games Launcher，并下载本项目；中断后可以重复运行。

```powershell
irm https://raw.githubusercontent.com/YUUKUMOTATSU/TaxiSimulator/claude/great-galileo-h7q970/unreal/setup.ps1 | iex
```

之后只剩一件事要自己做：在 Epic Games Launcher 里登录，安装虚幻引擎 5.8。

手动安装时需要：

- Windows 10 22H2 或 11，内存 32 GB，显卡 8 GB 显存（RTX 或 RX 6000 以上），空余 40 GB（不含虚幻本身）
- 虚幻引擎 5.8（Epic Games Launcher 安装）
- Visual Studio 2026（Community 免费版即可）：
  - 工作负载：使用 C++ 的游戏开发（Game development with C++）
  - 单个组件：MSVC Build Tools v14.50 for x64/x86、.NET Framework 4.8 SDK。虚幻 5.8 不支持更新的 MSVC 14.51，所以 14.50 要手动勾选
- Git；Python 3.11 以上可选，没有时用虚幻自带的

先只检查电脑，不改任何东西：

```powershell
powershell -ExecutionPolicy Bypass -File unreal\build.ps1 -Check
```

全部搭建并启动游戏：

```powershell
powershell -ExecutionPolicy Bypass -File unreal\build.ps1
```

以上是银座；美滨区在命令后面加 `-Area mihama`：

```powershell
powershell -ExecutionPolicy Bypass -File unreal\build.ps1 -Area mihama
```

分步执行用 `-Step`：`assets` 生成模型和贴图，`compile` 编译，`level` 搭建关卡，`play` 启动，`tour` 自动驾驶并截图测帧率，`package` 打包成独立程序。
完整日志在 `unreal\logs`。

## 操作

| 动作 | 键盘 | PS5 手柄 |
|---|---|---|
| 油门 / 刹车 | W / S | R2 / L2 |
| 转向 | A D | 左摇杆 |
| 环视 / 向后看 | 鼠标 / V | 右摇杆 / R3 |
| 视角（追尾、引擎盖、驾驶舱） | C | ↑ |
| 计价器（空車 → 賃走 → 支払） | T | △ |
| 回送 | B | CREATE |
| 左后自动门 | G | □ |
| 前进 / 倒车 | R，或停稳后按住刹车 | → |
| 手刹 | 空格 | ✕ |
| 转向灯 | Q / E | L1 / R1 |
| 大灯 / 喇叭 | F / H | ← / L3 |
| 白天 → 傍晚 → 夜晚 | N | 触摸板 |
| 下雨 | K | ↓ |
| 自动驾驶 | P | OPTIONS |
| 放回路上 / 收起说明 / 隐藏界面 | 退格 / F1 / F2 | |

开到路段尽头会淡出，再从对向车道开回来。

## 驾校考试模式

开驾校的教习车练第一阶段的技能考试（修了検定）。车是单独做的，尺寸按丰田 2018 至 2025 年的教习车（卡罗拉 Axio 车身，自动挡）：方向盘、转向灯拨杆、挡杆、手刹、踏板、仪表指针、警告灯、启动键、安全带、教练席的面板和副刹车都会动，三面后视镜实时照出车后。场地是一整套教习所路线：外周路、干道、两条 S 路、两条直角弯、坡道、道口、带信号灯的十字路口，路缘高 10 厘米；宽度、半径、坡度按《道路交通法施行规则》别表第三。倒车入库、锐角弯、侧方停车也在场地里。不需要先搭银座。

```powershell
powershell -ExecutionPolicy Bypass -File unreal\build.ps1 -Area exam
```

加 `-Step tour` 会自动跑一遍检查并截图，结果在 `Saved\Shots\Exam`。

| 动作 | 手柄 | 键盘 |
|---|---|---|
| 方向 / 保持角度 | 左摇杆 / 按住左摇杆 | A D / Shift |
| 油门 / 刹车 / 轻刹车 | RT / LT / 轻按 LT | W / S / X |
| 换挡 P R N D | 十字键上下 | 1 2 3 4 |
| 手刹 | A | 空格 |
| 转向灯 / 双闪 | LB、RB / X | Q、E / G |
| 启动键（踩住刹车再按） | Y | I |
| 安全带 | 十字键右 | B |
| 车灯 / 喇叭 | | F / H |
| 看侧镜 / 左右 / 侧后方 | 右摇杆推一点 / 推多一点 / 推到底 | 按住 U O / J L / N M |
| 看车内后视镜 / 仪表 | 按住右摇杆 / 往下推 | 按住 Z / K |
| 随便看 | | 鼠标 |
| 车窗 | 十字键左 | R |
| 上下车；开门、关门 | B：按住转动车门，松手停住 | 按住 Y |
| 座椅、靠背、方向盘、镜子、门锁 | 长按 X 打开，左摇杆或十字键选和调，A 确定 | Tab，方向键，回车 |
| 在车外走路 / 看 / 锁车 | 左摇杆 / 右摇杆 / X | W A S D / 鼠标 / ; |
| 成绩表 | 触摸板 | F3 |
| 开始模拟考试 | 长按菜单键 1 秒 | F4 |
| 考试中暂停、换字幕、放弃 | 菜单键 | P |
| 视角（驾驶座、车后、引擎盖、俯视） | 返回键 | C |
| 换场地 / 重来 | 菜单键 | T / 退格 |

从 P 挂出要先踩住刹车；熄火要停稳挂到 P。转过弯转向灯会自己弹回，变道后要自己关。

考官一直在旁边打分：100 分起扣，70 分合格，项目、分数和中止条件照警察庁的场内考试标准。

- 练习：犯了什么错当场显示。红色是扣分，黄色是特别扣分项目的第 1 次（先不扣，第 2 次起一起扣），蓝色是不计分的提醒。
- 模拟考试：一场完整的考试，手柄就能从头考到尾，大约 13 分钟，2.3 公里。
  1. 站在车前开始。绕车看前后左右和车底，看后方，开门上车。
  2. 关门前留 10 厘米停一下再看一眼后方。调座椅、靠背、方向盘和三面镜子，锁门，系安全带，踩住刹车点火。每次上车都是乱的，要自己调好。
  3. 试开到出发点，这一段不扣分。停好后考官宣布开始。
  4. 考官一段一段报路，字幕可以选中文、日文、两种都要或不显示。走错了考官会带你绕回来。
  5. 停到终点杆子旁边，拉手刹、挂 P、熄火，看后方，下车关门锁车，考试结束，这时才公布成绩表。
- 考官的日语声音用 Windows 自带的语音合成在本机生成：先在 设置 → 时间和语言 → 语音 → 添加语音 里装日语，再运行一次下面这条。没有生成时只有字幕。

  ```powershell
  powershell -ExecutionPolicy Bypass -File unreal\voice.ps1
  ```

  想换男声，在后面加 `-Voice Ichiro`；说得太快，加 `-Rate 0.9`。读错的词写进 `TokyoTaxi/Content/Exam/readings.csv`，字幕不受影响。

- 考试中不显示数值，也不提示扣分。撞上、闯红灯、低于 70 分等会当场中止：画面停住，告诉你原因，可以从这个课题前重来（成绩不算正式），也可以看成绩表。想低于 70 分也开完，把 `DefaultExam.ini` 的 `KeepGoing` 改成 True。
- 成绩表每一行写明哪一段、哪条口令、当时的数值和标准。
- 道口有时会响：两盏红灯交替闪，栏杆放下，等它停了、栏杆升起来再走。
- 看了没有按视线算：停在镜子或车窗方向 0.3 秒以上才算，只按一下不算；起步、变线前 3 秒以内要直接看侧后方。
- 走错路不扣分，绕回来的路上犯的错照样扣。
- 每次练习和考试都存成一个文本，在 `TokyoTaxi\Saved\Exam`：每 0.1 秒一行位置、速度、踏板、灯、视线，前面列出每处扣分的时间、地点、当时的数值、标准和条文。用记事本或 Excel 打开。觉得扣错了，看这个文件。

扣多少分、怎么写在 `TokyoTaxi/Content/Exam/points.csv`，判断用的界限（多少米、多少秒）在同一个目录的 `judge.json`，每个数旁边有说明，标着「標準」的来自警察庁标准，其余是可以调的初始值。改完重新启动就生效。

车的尺寸和性能在 `TokyoTaxi/Content/Exam/school_car.json`，场地的位置和尺寸都在同一个目录的 `course.json`（`yard_step0.json` 是只用来检查车轮判断的小场地），座椅高低、后视镜清晰度、手感数值在 `TokyoTaxi/Config/DefaultExam.ini`，改完重新启动就生效（只有车的尺寸要重做模型：`-Step assets`，再 `-Step level`）。

## 目录

```
build.ps1                     检查电脑、生成、编译、搭建、启动
TokyoTaxi/Source/.../Sim/     车辆、计价器、车流、声音、手柄协议、考试场地、逐轮判断与考官打分（不依赖引擎，可单独测试）
TokyoTaxi/Source/.../         出租车、街道运行、界面（虚幻 C++）
TokyoTaxi/Content/Python/     自动建材质、导入模型、摆放关卡、截图
tests/                        不装虚幻也能跑的检查
```

模型、贴图、关卡都由脚本生成，不进仓库。

## 还没有的

行人、乘客与接单流程、店内人员；两个片区以外的区域，片区之间也不相连。车名与店名归各自权利人，公开发布前需要授权或改名。

贴图：[Poly Haven](https://polyhaven.com/license)（CC0）。字体：Noto Sans JP、Shippori Mincho、Cormorant Garamond、Montserrat（SIL OFL 1.1）。
地图数据 © [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors（ODbL）。
