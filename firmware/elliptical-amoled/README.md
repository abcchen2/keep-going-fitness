# 椭圆机圆屏固件

适用板型为微雪 ESP32-S3-Touch-AMOLED-1.75C，使用 CO5300 466×466 显示屏、CST9217 触摸和 AXP2101 电源管理。[BLE 协议](../../docs/PROTOCOL.md) · [界面设计与原型图](../../docs/elliptical-amoled/椭圆机圆屏界面设计说明.md)

## 构建与烧录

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

点中央阻力数值开始或暂停运动，长按 BOOT 至少两秒再松开即可结束。本地保存最近 30 次有效时长满 30 秒的运动摘要。在串口发送大写 `H` 可读取历史记录。

## 开发

`src/` 包含固件与内嵌字形。修改协议或运动计数逻辑后，可在本目录用桌面 C++ 编译器运行回归测试。

```sh
c++ -std=c++17 test/protocol_workout.cpp src/ftms.cpp -o /tmp/protocol_workout
/tmp/protocol_workout
```

界面预览和字体生成脚本位于 `tools/`，使用 Pillow 和 Windows 的 Noto Sans SC 字体。常规构建直接使用已纳入版本控制的字形。[字体许可证](LICENSE-NOTO.txt)
