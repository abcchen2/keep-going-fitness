# 椭圆机圆屏固件

适用板型为微雪 ESP32-S3-Touch-AMOLED-1.75C，使用 CO5300 466×466 显示屏、CST9217 触摸和 AXP2101 电源管理。[BLE 协议](../../docs/PROTOCOL.md) · [界面设计与原型图](../../docs/elliptical-amoled/椭圆机圆屏界面设计说明.md)

## 构建与烧录

独立版仅声明一个应用分区 `app0`（`ota_0`），地址 `0x10000`，大小 3 MiB。开机直接进入椭圆机。首次从双系统或旧 factory 版迁移时，请执行一次下方的 PlatformIO 烧录命令，或使用发布包里的分段烧录命令。两种方式都保留 `0x9000` 处的 NVS。之后在相同分区布局上升级，只需把新版应用写到 `0x10000`。需要保留历史时，请勿整片擦除。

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

## 运动记录

点中央阻力数值或短按 BOOT 可切换运动状态。长按 BOOT 至少两秒再松开，运动中会结束本次运动，空闲时会重新扫描设备。本地保存最近 30 次有效时长满 30 秒的运动摘要。在串口发送大写 `H` 可读取 CSV 历史记录，发送大写 `J` 可读取与 App 同构的 JSON 数组。

每条摘要对齐 App 字段与单位，保留 8 项：`t`（开始时间，UTC 毫秒时间戳）、`sec`（有效运动秒数，扣除暂停）、`m`（距离，米）、`kcal`（消耗热量，千卡）、`rpm`（平均踏频，转/分钟）、`res`（平均阻力档位）、`hr`（平均心率，次/分钟）和 `hrMax`（最高心率，次/分钟）。踏频和阻力按有效踩踏样本的时间加权，心率只计入运动中最近五秒内更新的有效读数。旧版 `sessions1` / `sessions2` 记录可直接读取，并在下次保存时自动迁移；缺失字段在 CSV 中输出为空、在 JSON 中输出为 `null`。

首次使用或完全断电后，在 115200 波特率串口发送大写 `T` 加 10 位 Unix 秒数或 13 位 Unix 毫秒数及换行即可校时（例如在 PowerShell 执行 `'T' + [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()`），发送后固件回复 `[CLOCK] UTC set`。校时后会同步写入板载 PCF85063 硬件 RTC 与 ESP32 RTC 内存；在开始运动前校时，运动暂停再恢复仍沿用第一次开始的时间。若时钟基准失效，开始时间记为缺失，其余数据照常保存。

## 开发

`src/` 包含固件与内嵌字形。修改协议或运动计数逻辑后，可在本目录用桌面 C++ 编译器运行回归测试。

```sh
c++ -std=c++17 test/protocol_workout.cpp src/ftms.cpp -o /tmp/protocol_workout
/tmp/protocol_workout
```

界面预览和字体生成脚本位于 `tools/`，使用 Pillow 和 Windows 的 Noto Sans SC 字体。常规构建直接使用已纳入版本控制的字形。[字体许可证](LICENSE-NOTO.txt)
