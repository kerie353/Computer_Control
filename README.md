# AeroLock-Z 计算机控制实验

当前 Uno R3 实验用 TB6612 驱动电机，并读取编码器的输出轴角度。控制代码调用 `setMotorDuty()` 设置带方向的占空比，调用 `readMotorAngleDeg()` 读取相对启动位置的累计角度。

```text
core/
├── control/      # Arduino Sketch、电机接口、统一参数 config.h
└── tool/         # 预留给实验数据处理工具
docs/             # 原方案、控制框图和接线说明
output/           # 实测 CSV 和结果图
```

在 VS Code 编辑 [config.h](./core/control/config.h) 和 [控制程序](./core/control/control.ino)。Arduino IDE 直接打开同一份 `control.ino`，选 `Arduino Uno` 编译和烧录。使用说明见 [Arduino 开发与接线](./docs/arduino.md)。

课程资料见 [总体方案](./docs/00_总体方案设计书.md)、[控制理论](./docs/01_控制理论与数学建模手册.md)、[硬件与通信](./docs/02_硬件PCB与软件通信架构设计.md)、[演示与排期](./docs/03_现场演示剧本与70工时排期表.md)、[预算](./docs/04_250元预算核算与降本优化方案.md) 和 [控制框图](./docs/discrete-control-block-diagram.html)。
