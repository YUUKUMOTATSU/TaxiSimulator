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
| 转头 | 右摇杆 | 鼠标 |
| 视角（驾驶座、车后、引擎盖、俯视） | 返回键 | C |
| 换场地 / 重来 | 菜单键 | T / 退格 |

从 P 挂出要先踩住刹车；熄火要停稳挂到 P。转过弯转向灯会自己弹回，变道后要自己关。

车的尺寸和性能在 `TokyoTaxi/Content/Exam/school_car.json`，场地的位置和尺寸都在同一个目录的 `course.json`（`yard_step0.json` 是只用来检查车轮判断的小场地），座椅高低、后视镜清晰度、手感数值在 `TokyoTaxi/Config/DefaultExam.ini`，改完重新启动就生效（只有车的尺寸要重做模型：`-Step assets`，再 `-Step level`）。

## 目录

```
build.ps1                     检查电脑、生成、编译、搭建、启动
TokyoTaxi/Source/.../Sim/     车辆、计价器、车流、声音、手柄协议、考试场地与逐轮判断（不依赖引擎，可单独测试）
TokyoTaxi/Source/.../         出租车、街道运行、界面（虚幻 C++）
TokyoTaxi/Content/Python/     自动建材质、导入模型、摆放关卡、截图
tests/                        不装虚幻也能跑的检查
```

模型、贴图、关卡都由脚本生成，不进仓库。

## 还没有的

行人、乘客与接单流程、店内人员；两个片区以外的区域，片区之间也不相连。车名与店名归各自权利人，公开发布前需要授权或改名。

贴图：[Poly Haven](https://polyhaven.com/license)（CC0）。字体：Noto Sans JP、Shippori Mincho、Cormorant Garamond、Montserrat（SIL OFL 1.1）。
地图数据 © [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors（ODbL）。
