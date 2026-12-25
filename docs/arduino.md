# Arduino 开发与接线

在 VS Code 编辑 [控制源码](../core/control/control.ino)，所有可调参数集中在 [config.h](../core/control/config.h)。保存后，在 Arduino IDE 打开同一份 `core/control/control.ino`，选择 **Arduino Uno** 和对应 USB 串口后编译或上传。实测 CSV 和结果图放在 `output/`。

## 默认接线

| Uno R3 | 对端 |
| --- | --- |
| D2、D3 | 编码器黄线（A 相）、绿线（B 相） |
| D4、D5 | TB6612 `STBY`、`PWMA` |
| D7、D8 | TB6612 `AIN1`、`AIN2` |
| 5V | 编码器蓝线 |
| GND | 编码器黑线、TB6612 `GND`、V1534 `GND` |

TB6612 的 `VM` 和 `VCC` 分别接 V1534 的 `+12V` 和 `+5V`。电机红、白线分别接 `AO1`、`AO2`。Uno 用电脑 USB 供电。

`config.h` 中的 `PinConfig` 对应接线，`MotorConfig` 对应电机参数，`TelemetryConfig` 对应串口和采样。直接改字段右侧的数值。例如将 `samplePeriodMs` 从 `200` 改成 `20`，角度记录就从 5 Hz 改成 50 Hz。默认串口为 **115200 baud**，输出格式为 `time_ms,angle_deg`。

## 控制接口

在 `setup()` 里调用一次 `beginMotor()`。电机接口声明在 [motor_io.h](../core/control/motor_io.h)。

- `setMotorDuty(35.0f)` 和 `setMotorDuty(-35.0f)` 分别向两个方向施加 35% 占空比。范围为 `-100` 到 `100`，传 `0` 使电机自由滑行。占空比保持到下次调用。`MotorConfig` 里的 `initialDutyPercent` 默认是 `0`，设为非零值会使电机在复位后启动。
- `readMotorAngleDeg()` 返回输出轴相对启动位置的累计角度，单位是度。默认按每电机轴转 11 个脉冲、78:1 减速比和四倍频计算，得出每输出轴转一圈 **3432 个计数**。
