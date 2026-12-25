# STM32F103C8T6 接收 2D 激光雷达并在 RViz2 显示

雷达 TX → STM32 USART1_RX（PA10）→ USART1_TX（PA9）→ CH340 → Linux → ROS 2 `/scan` → RViz2。两段数据串口都用 **230400、8N1、无流控**。STM32 透传二进制数据，LDROBOT 官方驱动负责校验、组圈和发布 `sensor_msgs/msg/LaserScan`，RViz2 将扫描显示成平面点云。

按现有 `激光雷达上位机/使用手册.md` 的实测记录，五线雷达可能需要 `54 A0 04 00 00 00 00 5E` 启动命令。固件在上电静默约 500 ms 后通过 **USART2_TX（PA2）** 尝试启动，持续无数据时每秒重试一次。上电自动出数的型号可以悬空雷达 RX。标准 LD06 的连接器是四芯，请按手头五线型号的资料核对各线功能、额定电压和电平。固件和 RViz2 以 `54 2C` 开头、每帧 47 字节的 LD06 兼容数据流为前提。[LD06 开发手册](https://www.yahboom.net/xiazai/LiDar-LD06/LDROBOT_LD06_Development_manual.pdf) · [LDROBOT ROS 2 驱动](https://github.com/ldrobotSensorTeam/ldlidar_stl_ros2)

## 1. 编译与烧录

接好下方的 ST-Link 和板子电源，STM32 的 BOOT0 置 0。进入 `2D_Lidar_test` 目录执行以下命令。如果 `pio` 已在 `PATH` 中，可直接用 `pio`。PlatformIO 首次执行上传时会下载 OpenOCD 等工具。

```sh
~/.platformio/penv/bin/pio run -d stm32f103c8t6/2D_Lidar_test
~/.platformio/penv/bin/pio run -d stm32f103c8t6/2D_Lidar_test -t upload
```

上传完成后，如板子没有自动开始运行，按一下 RESET。若 OpenOCD 报 `open failed`，先用 `lsusb` 检查 ST-Link 是否枚举。枚举成功后再检查探针的 USB 权限、目标板供电、共地及 SWD 接线。[PlatformIO ST-Link 配置](https://docs.platformio.org/en/latest/plus/debug-tools/stlink.html)

若 `lsusb` 显示 `0483:3748` 且 OpenOCD 报 `LIBUSB_ERROR_ACCESS`，Ubuntu 可用下面的 udev 规则授权本地用户访问这款 ST-Link V2。系统可能要求管理员密码。规则生效后，用普通用户重试 `pio run -t upload`。[PlatformIO Linux udev 说明](https://docs.piolabs.com/core/install/udev-rules)

```sh
printf '%s\n' 'SUBSYSTEM=="usb", ENV{DEVTYPE}=="usb_device", ATTR{idVendor}=="0483", ATTR{idProduct}=="3748", MODE="0660", GROUP="plugdev", TAG+="uaccess"' \
  | sudo tee /etc/udev/rules.d/60-stlink-v2.rules >/dev/null
sudo udevadm control --reload-rules
sudo udevadm trigger --action=add --subsystem-match=usb --attr-match=idVendor=0483 --attr-match=idProduct=3748 --settle
```

## 2. 启动 Linux 上位机

本机已有 ROS 2 Jazzy、RViz2 和 `colcon`，官方驱动已在 `.ros2` 编译。若换电脑，在 `2D_Lidar_test` 目录执行以下命令。已有补丁后的源码时，重新构建只需 `source` 和 `colcon build`。补丁补上 Ubuntu 24.04 编译所需的 `pthread.h`，也修复了近距离滤波在单组覆盖整圈时误删整组点的问题。以下命令适用于 zsh，Bash 中将 `setup.zsh` 和 `local_setup.zsh` 改成 `.bash` 版本。

```zsh
source /opt/ros/jazzy/setup.zsh
git clone https://github.com/ldrobotSensorTeam/ldlidar_stl_ros2.git .ros2/src/ldlidar_stl_ros2
git -C .ros2/src/ldlidar_stl_ros2 checkout --detach bf668a89baf722a787dadc442860dcbf33a82f5a
git -C .ros2/src/ldlidar_stl_ros2 apply "$PWD/ldlidar_jazzy.patch"
colcon --log-base .ros2/log build --base-paths .ros2/src --build-base .ros2/build \
  --install-base .ros2/install --packages-select ldlidar_stl_ros2 \
  --cmake-args -DBUILD_TESTING=OFF -DCMAKE_CXX_STANDARD=17
```

插入 CH340 后，用 `~/.platformio/penv/bin/pio device list` 或 `ls -l /dev/serial/by-id/` 查端口。以下以 `/dev/ttyUSB0` 为例。有多块 USB 转串口时，优先使用 CH340 对应的 `/dev/serial/by-id/...` 路径。若提示 `Permission denied`，用 `ls -l /dev/ttyUSB0` 核对设备属组。Ubuntu 上通常由 `dialout` 组访问，运行 `sudo usermod -aG dialout "$USER"` 后注销并重新登录。

```zsh
source /opt/ros/jazzy/setup.zsh
source .ros2/install/local_setup.zsh
ros2 launch ./ld06_rviz.launch.py port:=/dev/ttyUSB0
```

启动文件会打开 RViz2，加载官方 `/scan` 显示配置，固定坐标系为 `base_laser`。用 `ros2 topic hz /scan` 看扫描频率。点云若相对实物镜像，重新启动时加 `counterclockwise:=false`。只采集话题时加 `rviz:=false`。

### 串口排查

关闭 ROS 现场的驱动、浏览器上位机及串口监视器，再用现有 Python 上位机验证。连续增长的帧计数表示接收到了 CRC 正确的 47 字节帧。把 `--no-plot --seconds 5` 去掉即可打开极坐标窗口，需要 Matplotlib。

```sh
python3 '../激光雷达上位机/Python上位机/ld19_viewer.py' \
  --port /dev/ttyUSB0 --baud 230400 --no-send-start --no-plot --seconds 5
```

字节数为零时，检查雷达电源、是否需要 PA2 的启动命令、两段 TX → RX 和共地。收到字节但正确帧数始终为零时，确认 230400 波特率、雷达接口电平和协议，再缩短信号线。STM32 优先使用 8 MHz 外部晶振，若板子无晶振会回退到 HSI。有逻辑分析仪时可分别检查 PA10 和 PA9 是否都能解出 `54 2C` 帧头，230400 波特率的单比特约为 4.34 µs。

## 3. 接线

先断电，按板子和雷达实际丝印或手册辨认引脚。

| 部件引脚 | 接到 | 说明 |
| --- | --- | --- |
| 雷达 VCC | 独立稳压电源正极 | 确认这款雷达额定 5 V 后用 5 V 电源，建议预留启动电流，电源可选 1 A。 |
| 雷达 GND、5 V 电源负极 | STM32 GND | 电源和通信设备共地。 |
| 雷达 TX | STM32 **PA10** | USART1_RX，按 3.3 V TTL 信号接线。 |
| 雷达 RX | STM32 **PA2** | USART2_TX，仅在雷达需要启动命令且确认 RX 为 3.3 V TTL 时接。 |
| 雷达 TIME / SYNC | 悬空 | 当前单雷达显示无需硬件同步。 |
| CH340 RXD | STM32 **PA9** | USART1_TX，使用支持 3.3 V TTL 的 CH340 模块。 |
| CH340 GND | STM32 GND | 共地后将 CH340 插到电脑 USB。 |
| CH340 TXD、VCC | 悬空 | 上位机接收数据即可。 |
| ST-Link SWDIO | STM32 **PA13 / SWDIO** | 用 SWD 烧录。 |
| ST-Link SWCLK | STM32 **PA14 / SWCLK** | 用 SWD 烧录。 |
| ST-Link GND | STM32 GND | 必接。 |
| ST-Link VTref（若为参考电压输入） | STM32 **3.3 V** | 若探针端口是 3.3 V 电源输出且 STM32 已供电，探针的电源输出悬空。 |
| ST-Link NRST（可选） | STM32 NRST | 可用于连接时复位。 |

STM32 开发板可由自己的 USB 或板子标注的电源输入供电。雷达、STM32、CH340 和 ST-Link 的地相连，各自电源按上表接入。[STM32F103 参考手册](https://www.st.com/resource/en/reference_manual/rm0008-.pdf)
