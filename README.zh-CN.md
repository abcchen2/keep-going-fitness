# Keep Going（健身器续命）

莫比 (Mobi) 已经倒闭，服务器关停后官方 App 无法登录，椭圆机和单车也就无法调阻力。这个 App（安卓和 iOS）不需要登录，直接用蓝牙连接莫比的椭圆机、单车、划船机和跑步机，按官方 App 的协议工作。

协议是从官方 App 3.5.9.1 和 4.5.17 反编译分析出来的，细节见 [docs/PROTOCOL.md](docs/PROTOCOL.md)。本项目由 [椭圆机续命 keep-going-elliptical](https://github.com/abcchen2/keep-going-elliptical)（Kiroween 2026，Resurrection 类别）发展而来。

## 声明

本项目为个人独立项目，与莫比 (Mobi)、AnyTum 或其任何后续权利方无关，未获其认可或授权。作者在厂商停服后为自用设备开发，不含官方 App 的任何代码、图片或其他素材；蓝牙协议系根据设备实际行为重新实现，目的是让自有硬件继续可用。

[English README](README.md) · [测试单车、划船机或跑步机](docs/TESTING.zh-CN.md) · 本项目参加 Kiroween 2026（Resurrection 类别），使用 MIT 许可证。

## 支持的器材

| 器材 | App 调阻力 | 记录锻炼 | 状态 |
|---|---|---|---|
| 椭圆机 | 可以 | 可以 | 已在作者的 2.0 盒子椭圆机上测试 |
| 单车 | 可以（命令与椭圆机相同） | 可以 | 按官方 App 实现，等待志愿者日志 |
| 划船机 | 不可以，请在机器上调 | 可以（2.0 盒子上传模式 2/3、FTMS） | 只发送划桨间隔的划船机显示"暂不支持" |
| 跑步机 | **绝不：只读** | 可以 | App 绝不启动、停止或调节跑步机 |

**跑步机安全。** 官方 App 会自己启动和停止跑带，本 App 不会。每一次蓝牙写入都要经过写入闸门：在确认机器类型之前先暂存，一旦确认是跑步机（根据名字、类型上报、跑步机专有的数据帧，或者同一台设备以前就是跑步机），就永久丢弃。请使用跑步机自身的按键和安全锁。

## 支持的控制盒

自动识别四种协议，识别顺序与官方相同：

| 协议 | 特征 | 阻力控制方式 |
|---|---|---|
| 莫比 2.0 | 服务 0x8800 | 先写 88FF 解锁 `11 82 07`，再写 880F `02 位数 档位` |
| 莫比 1.0 | 服务 FFE0，0xAB 帧 | 写 FFE3 `AB 03 00 TT SS 档位 xx`，TT/SS/xx 从机器上报帧拷贝 |
| 环通 | 服务 FFF0，名字 `MOBI-E…` | 每秒写一次 FFF2 `20 C1 档位 00 校验` |
| FTMS | 服务 0x1826 | 写 2AD9 `04 档位×10`（1 字节） |

## 使用

1. 器材通电，运动几秒钟唤醒蓝牙盒子。关掉官方 App 和其他可能连着器材的 App。
2. 打开本 App，点「扫描设备」。名字以 MOBI / MB- 开头的设备会高亮显示，点它连接。
3. 椭圆机和单车连接后用 + / − / 档位条调阻力。“机器反馈”是机器回报的当前档位（环通主板不回报，显示的是 App 正在保持的档位）。划船机的阻力请在机器上调；跑步机只显示只读提示。
4. 运动页显示用时、里程、热量、心率和随器材变化的数据：踏频（椭圆机、单车），桨频和划桨数（划船机），速度、坡度和步频（跑步机）。开始运动自动开始计时，停止运动 60 秒后自动暂停（可在设置里修改）。长按「长按结束」后保存为一条锻炼记录（30 秒以上才保存）。
   - 里程和热量优先用机器上报的值。机器不报时，椭圆机和单车按官方公式计算；划船机和跑步机没有官方公式，显示为未上报（跑步机的里程按速度 × 时间计算）。
   - “消耗 kcal/分”可以用来检查热量是否合理：正常大约 3–15，上限 20。觉得偏高或偏低，可以在设置里换算法或调热量系数。算法细节见 [docs/PROTOCOL.md 第 7 节](docs/PROTOCOL.md)。
5. 界面跟随系统语言：中文系统显示中文，其他语言显示英文；运动中切换语言不会中断锻炼。
6. 没有莫比器材时，可以点「没有莫比器材？体验演示模式」，选择椭圆机、单车、划船机或跑步机，用模拟器材体验全部功能，不需要蓝牙权限。

运动时屏幕保持常亮。环通主板要求 App 每秒发送一次档位，请让 App 保持在前台。

### 调不动时

- 展开「日志与调试」，看协议识别结果，以及 `WRITE … [..]` 有没有“写入失败”。
- 在「设置」里强制指定协议，例如私有协议和 FTMS 都试一下。
- FTMS 机型可以在设置里换“阻力编码”。
- 「发送原始指令」可以直接往任意特征写十六进制，方便自己测试。
- 「复制日志」可以把完整日志贴给别人分析。

## 编译

需要 JDK 17 和 Android SDK 34。

```powershell
# Windows
$env:JAVA_HOME="C:\Program Files\jdk17"
.\gradlew.bat assembleDebug
```

```bash
# macOS / Linux
./gradlew assembleDebug
```

输出文件：`app/build/outputs/apk/debug/app-debug.apk`。也可以直接用 Android Studio 打开本目录。

最低支持 Android 8.0 (API 26)。Android 11 及以下扫描蓝牙需要定位权限，并且要打开系统定位开关。

## ESP32 圆屏固件

微雪 ESP32-S3-Touch-AMOLED-1.75C 固件在本仓库内用 PlatformIO 独立构建，与 Android App 共用 BLE 协议文档。[固件源码与构建说明](firmware/elliptical-amoled/README.md) · [界面设计与原型图](docs/elliptical-amoled/椭圆机圆屏界面设计说明.md)

## iOS（自签自用）

`ios/` 里是原生 SwiftUI 版（spec：`.kiro/specs/ios-app`）：连接、四种控制盒的阻力控制、所有器材类型（包括跑步机写入闸门）、锻炼统计、锻炼记录和设置（“我的”页、高级设置）、演示模式和日志。

不需要 Mac。`.github/workflows/ios.yml` 在 GitHub 的 Mac 机器上编译出**未签名**的 IPA（构建产物 `keep-going-fitness-ipa`；推送 `v*` 标签时附在 Release 里）。用免费 Apple ID 装到自己的 iPhone：

1. Windows 上安装 [Sideloadly](https://sideloadly.io/)，以及 **Apple 官网下载**的 iTunes 和 iCloud（Microsoft Store 版本不行）。
2. 用数据线连接 iPhone 并信任电脑，把 `keep-going-fitness-unsigned.ipa` 拖进 Sideloadly，填 Apple ID 后开始安装。
3. iPhone 上：设置 → 隐私与安全性 → 打开**开发者模式**（需要重启）；再到 设置 → 通用 → VPN 与设备管理，信任你的 Apple ID。
4. 免费 Apple ID 的签名 7 天后失效（最多 3 个自签应用）。到期前用 Sideloadly 重新签名即可，应用和数据都保留。

第一版的限制：请让 App 保持在前台。锁屏后 iOS 会挂起 App，环通主板的每秒心跳会停，连接也可能断开。Xcode 工程和 `.strings` 文件在 CI 里由 `ios/project.yml` 和安卓的 `strings.xml` 生成（`scripts/gen-ios-strings.ps1`）。

## 代码结构

```
app/src/main/java/com/keepgoing/elliptical/
├── EllipticalController.kt   扫描、连接、重连、协议选择、阻力指令合并
├── ble/
│   ├── GattLink.kt           串行 GATT 队列（一次只执行一个操作，带超时）
│   ├── WriteGate.kt          跑步机写入闸门（暂存 / 发送 / 丢弃每一次写入）
│   ├── BleUuids.kt           UUID 常量
│   └── Bytes.kt              字节工具
├── protocol/
│   ├── ProtocolDetector.kt   协议识别（与官方顺序一致）
│   ├── V2Protocol.kt         莫比 2.0
│   ├── V1Protocol.kt         莫比 1.0
│   ├── HuanTongProtocol.kt   环通（1Hz 心跳）
│   ├── FtmsProtocol.kt       FTMS 莫比变体
│   ├── DemoMachine.kt        演示模式（模拟各类器材）
│   ├── Frames.kt             单车 / 划船机 / 跑步机数据帧解析
│   └── ResistanceTables.kt   官方型号 → 阻力范围表
├── workout/                  锻炼统计（1Hz 累加）、官方热量公式
├── model/                    状态与设置
└── ui/                       Compose 界面
ios/KeepGoing/                SwiftUI 版，文件名与 Kotlin 一一对应（Ble/、Protocol/、Workout/、UI/）
app/src/test/                 单元测试：写入闸门、数据帧解析、器材类型
.kiro/                        Kiro 的 specs、steering、hooks
```

## 声明

本项目只用于让用户继续使用自己已经购买的设备，与莫比官方无关。仓库里不包含官方 App 的代码、图片或其他资源，所有代码都是本项目自己编写的。为了兼容，仓库包含以下事实和数值数据，每一项都在 [docs/PROTOCOL.md](docs/PROTOCOL.md) 中注明了来源位置：

- 蓝牙 UUID 和命令、数据的字节格式；
- 各型号的阻力范围；
- 官方热量公式的系数和 97 项查找表，使计算结果与官方 App 一致。

反编译结果只在开发者本机用于分析，没有公开。

许可证：[MIT](LICENSE)。
