# 固件开发

在 VS Code 打开仓库根目录，编辑源码并保存。Arduino IDE 打开仓库里的同一个 `.ino` 文件，选择对应开发板和上传方式。每个 Sketch 单独放一个文件夹，主 `.ino` 与文件夹同名。需要拆分代码时，在同一 Sketch 内添加 `.h` 和 `.cpp`。

## Uno R3 首次验证

1. 用 Arduino IDE 打开 [uno_blink.ino](./tests/uno_blink/uno_blink.ino)，开发板选择 `Arduino Uno`。需要的开发板包是 `Arduino AVR Boards`。
2. 点击 **Verify（✓）**，检查源码能否为 Uno R3 编译。
3. 用 USB 数据线连接 Uno R3，选中对应串口，点击 **Upload（→）**。上传成功后，板载 `L` 灯应每隔 250 ms 切换一次亮灭。

## 正式固件目录规划

| Sketch | 开发板与用途 |
| --- | --- |
| `arduino_target/arduino_target.ino` | Uno R3，生成实验参考轨迹 |
| `stm32_control/stm32_control.ino` | STM32，运行实时离散控制与编码器反馈 |
| `esp32_cockpit/esp32_cockpit.ino` | ESP32，读取雷达参考角、转发遥测并提供网页监控 |

目前仓库提供 Uno 的独立验证程序。正式固件和其余板卡的验证程序将在开发时加入。

Git 提交源码和必要的说明。Arduino IDE 的 `build/` 导出目录已由仓库忽略规则覆盖，开发板工具链由各成员在本机安装。
