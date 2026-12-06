# 椭圆机圆屏固件

适用板型为微雪 ESP32-S3-Touch-AMOLED-1.75C，使用 CO5300 466×466 显示屏、CST9217 触摸和 AXP2101 电源管理。[BLE 协议](../../docs/PROTOCOL.md) · [界面设计与原型图](../../docs/elliptical-amoled/椭圆机圆屏界面设计说明.md)

## 构建与烧录

独立版仅声明一个应用分区 `app0`（`ota_0`），地址 `0x10000`，大小 3 MiB。开机直接进入椭圆机。首次从双系统或旧 factory 版迁移时，请执行一次下方的 PlatformIO 烧录命令，或使用发布包里的分段烧录命令。两种方式都不会改动 `0x9000` 处的 NVS 和 `0x1910000` 处的数据分区。之后在相同分区布局上升级，只需把新版应用写到 `0x10000`。运动记录存在数据分区里，重刷固件不会丢失；只有整片擦除（`erase_flash`、烧录工具的“全部擦除”）或 `pio run --target uploadfs` 会清掉它们，需要时请先用串口 `J` 导出备份。

在仓库根目录执行以下命令。首次构建时，PlatformIO 会按本目录的配置下载工具链和库。

```sh
cd firmware/elliptical-amoled
python -m pip install platformio==6.2.0
python -m platformio run
```

连接目标板后，执行以下命令烧录并打开串口。连接多块板时，可在烧录命令末尾加上 `--upload-port` 和目标串口名。

```sh
python -m platformio run --target upload
python -m platformio device monitor --baud 115200
```

## 界面与操作

界面按最新的设计说明实现（仓库里的[界面设计说明](../../docs/elliptical-amoled/椭圆机圆屏界面设计说明.md)是早期版本，只含扫描页和运动页）。三组实际固件渲染图：[扫描与连接](../../docs/elliptical-amoled/固件界面-扫描与连接.png)、[运动](../../docs/elliptical-amoled/固件界面-运动.png)、[历史记录](../../docs/elliptical-amoled/固件界面-历史记录.png)。

- 扫描：开机自动扫描 30 秒，最多列出两台椭圆机，其余收进“其他设备 N 个”，那里的设备也可以点击连接。扫描结束后显示“已停止扫描”或“未找到设备”，蓝牙无法启动时显示“蓝牙不可用”。点设备进入“正在连接”，失败后可以重试或返回。
- 信号分级：≥ −60 dBm 为强，−75 到 −60 dBm 为中，低于 −75 dBm 为弱。
- 运动：开始踩踏自动开始。点时间暂停或继续；停止踩踏 5 秒后自动暂停，恢复踩踏自动继续。手动暂停后，要先停下踏板，再次踩踏才会自动继续。按住时间 1 秒后显示进度环，满 3 秒结束运动；中途松手则继续运动。
- 运动页中间一行是踏频、时速和心率。心率来自椭圆机手握传感器，没有数据时显示“--”和“手握测心率”。电量 ≤ 20% 时电池图标变红，≤ 10% 时提示条出现 3 秒。阻力指令失败时显示 3 秒红色提示。第一次进入运动页显示一次操作提示，约 5 秒后或第一次操作时收起。
- 暂停满 10 分钟，或断线后 10 分钟内没有重连，自动结束并保存。断线期间停止计时。结束后进入“运动完成”页，显示本次时长、距离和热量。
- 历史记录：扫描页右下角的时钟按钮进入，进入时暂停扫描，返回后恢复。列表可以上下拖动，点一条进入详情。详情第一页是时长、距离、热量和平均时速（距离 ÷ 时长），第二页是平均踏频、平均阻力、平均心率和最高心率。两页都可以删除这条记录，删除前会确认，删除失败会提示。
- 日期按北京时间（UTC+8）显示为“今天 / 昨天 / 12月1日”，不显示年份；超过 1 小时的时长显示为 1:05:30，并用较小字号。

## 运动记录

短按 BOOT 等同于点时间（暂停或继续）。长按 BOOT 至少两秒再松开，运动中会结束本次运动，空闲时会重新扫描设备。有效时长满 30 秒的运动摘要保存在 `spiffs` 数据分区（6.75 MB）上的 LittleFS 文件 `/workouts.bin` 里，最多 10000 条，超出后删除最早的记录。可以在屏幕上查看和删除。在串口发送大写 `H` 可读取 CSV 历史记录，发送大写 `J` 可读取与 App 同构的 JSON 数组，两者都从最新一条开始输出全部记录。

记录文件由 8 字节文件头（`KGWH`、版本 1、记录长度 32）和按时间从旧到新排列的 32 字节记录组成。新增记录直接追加；删除记录和超出上限时，先写出临时文件 `/workouts.tmp` 再替换原文件，中途断电后下次开机会自动恢复。文件头损坏时，原文件改名为 `/workouts.bad` 保留，再新建空文件。数据分区第一次挂载时会自动格式化。

每条摘要对齐 App 字段与单位，保留 8 项：`t`（开始时间，UTC 毫秒时间戳）、`sec`（有效运动秒数，扣除暂停）、`m`（距离，米）、`kcal`（消耗热量，千卡）、`rpm`（平均踏频，转/分钟）、`res`（平均阻力档位）、`hr`（平均心率，次/分钟）和 `hrMax`（最高心率，次/分钟）。踏频和阻力按有效踩踏样本的时间加权，心率只计入运动中最近五秒内更新的有效读数，平均心率只按有心率数据的时间计算。旧版固件存在 NVS 里的记录（`sessions1` / `sessions2` / `sessions3`，最多 30 条）在开机时自动搬进记录文件，校验无误后才从 NVS 删除；以后若临时刷回旧版固件，它新写进 NVS 的记录也会在下次刷回新版时并入。缺失字段在 CSV 中输出为空、在 JSON 中输出为 `null`。

首次使用或完全断电后，在 115200 波特率串口发送大写 `T` 加 10 位 Unix 秒数或 13 位 Unix 毫秒数及换行即可校时（例如在 PowerShell 执行 `'T' + [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()`），发送后固件回复 `[CLOCK] UTC set`。校时后会同步写入板载 PCF85063 硬件 RTC 与 ESP32 RTC 内存；在开始运动前校时，运动暂停再恢复仍沿用第一次开始的时间。若时钟基准失效，开始时间记为缺失，其余数据照常保存。

## 开发

`src/` 包含固件与内嵌字形。修改协议或运动计数逻辑后，可在本目录用桌面 C++ 编译器运行回归测试。

```sh
c++ -std=c++17 test/protocol_workout.cpp src/ftms.cpp -o /tmp/protocol_workout
/tmp/protocol_workout
c++ -std=c++17 -Isrc test/history_file.cpp src/history_file.cpp -o /tmp/history_file
/tmp/history_file
```

界面字形由 `tools/generate_fonts.py` 根据 `src/*.cpp` 里用到的字符生成，需要 Pillow 和 Noto Sans SC 可变字体（默认读取 `C:\Windows\Fonts\NotoSansSC-VF.ttf`，可用环境变量 `NOTO_SANS_SC` 指定）。改了界面文案后请重新生成 `src/fonts.h`；常规构建直接使用已纳入版本控制的字形。[字体许可证](LICENSE-NOTO.txt)

`tools/preview/` 可以在电脑上用真实的界面代码渲染各个画面，便于不烧录就检查布局：

```sh
c++ -std=c++17 -Itools/preview -Isrc tools/preview/render.cpp src/ui.cpp src/text.cpp -o /tmp/ui_preview
mkdir -p preview && /tmp/ui_preview preview
```
