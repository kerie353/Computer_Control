#pragma once

#include <Arduino.h>
#include <stdint.h>

// STM32F103C8T6 BluePill 主控。A 驱动靶标，B 驱动激光云台。
enum class MotorId { A, B };

struct AngleControlConfig {
  float kp;
  float ki;
  float kd;
  float direction;
  uint32_t periodMs;
};

struct MotorPins {
  uint32_t pwm;
  uint32_t direction1;
  uint32_t direction2;
  uint32_t encoderA;
  uint32_t encoderB;
};

struct MotorConfig {
  AngleControlConfig pid;
  uint16_t encoderPulsesPerMotorTurn;
  float gearboxRatio;
  MotorPins pins;
};

struct ProjectConfig {
  // TIM1 按两路共同周期触发。周期不同时用 1 ms 节拍分别计时。
  // 输出轴每圈计数 = 单相脉冲数 × 减速比 × 4。

  // A 靶标 JGA25-370，ESP32 给定角。TB6612 AO1、AO2 分别接电机红线、白线。
  MotorConfig motorA{
    .pid = {
      .kp = 0.5f,          // 比例增益，% / °
      .ki = 0.05f,          // 积分增益，% / (°·s)
      .kd = 0.00f,         // 微分增益，% / (°/s)
      .direction = -1.0f,  // 正角度误差对应负 PWM
      .periodMs = 5,       // 角度采样和 PID 更新周期，ms
    },
    .encoderPulsesPerMotorTurn = 11,  // 电机轴每转的单相脉冲数
    .gearboxRatio = 78.0f,            // 减速比 78:1，输出轴每圈 3432 计数
    .pins = {
      .pwm = PA6,          // TIM3_CH1 → TB6612 PWMA
      .direction1 = PB12,  // → TB6612 AIN1
      .direction2 = PB13,  // → TB6612 AIN2
      .encoderA = PB6,     // TIM4_CH1 ← 编码器黄线
      .encoderB = PB7,     // TIM4_CH2 ← 编码器绿线
    },
  };

  // B 激光 JGB37-520，雷达中心角。TB6612 BO1、BO2 分别接电机 1、6 脚。
  MotorConfig motorB{
    .pid = {
      .kp = 0.2f,         // 比例增益，% / °
      .ki = 0.05f,         // 积分增益，% / (°·s)
      .kd = 0.00f,        // 微分增益，% / (°/s)
      .direction = 1.0f,  // 正角度误差对应正 PWM，方向待实测
      .periodMs = 5,      // 角度采样和 PID 更新周期，ms
    },
    .encoderPulsesPerMotorTurn = 11,  // 电机轴每转的单相脉冲数
    .gearboxRatio = 19.0f,            // 减速比 19:1，输出轴每圈 836 计数
    .pins = {
      .pwm = PA7_ALT1,     // 物理引脚 PA7，TIM3_CH2 → TB6612 PWMB
      .direction1 = PB14,  // → TB6612 BIN1
      .direction2 = PB15,  // → TB6612 BIN2
      .encoderA = PA0,     // TIM2_CH1 ← 编码器 C1（4 脚）
      .encoderB = PA1,     // TIM2_CH2 ← 编码器 C2（3 脚）
    },
  };

  // 主控、TB6612FNG、编码器及串口对端共地。
  uint32_t pwmFrequencyHz{20000};  // TIM3 两路共用的 PWM 载波频率，Hz
  struct MainControlConfig {
    uint32_t reportMs{20};           // USART1 向 ESP32 或 FakeESP 上报双路状态，ms
    uint32_t radarBaudRate{115200};  // USART2 与雷达处理板的通信速率，bit/s
  } mainControl;

  struct PinConfig {
    uint32_t standby{PB5};  // → TB6612 STBY，两路共用，高电平使能

    // USART1 使用 BluePill 默认 Serial，USB support 选 None。
    // PA9  TX → ESP32 RX 或 CH340 RXD，发送状态
    // PA10 RX ← ESP32 TX 或 CH340 TXD，接收 A 目标角和 STOP

    // USART2 连接雷达处理板 STM32，主控接收中心角。
    uint32_t radarRx{PA3};  // 主控 RX ← 雷达处理板 TX
    uint32_t radarTx{PA2};  // 主控 TX → 雷达处理板 RX，当前只接收时可留空
  } pins;
};

constexpr ProjectConfig kConfig{};

// FakeESP 从本文件读取这些宏。显示周期只影响终端刷新，CSV 记录每帧数据。
#define HOST_BAUD_RATE 115200      // USART1 与 ESP32 或 CH340 的通信速率，bit/s
#define HOST_PORT "/dev/ttyUSB0"   // Ubuntu 上的 CH340 串口
#define HOST_SEND_MS 100           // FakeESP 发送角度的周期，ms
#define HOST_DISPLAY_MS 20         // FakeESP 终端显示周期，ms

// 主控与 FakeESP 的串口帧格式
#define TELEMETRY_SCALE 100        // 每度 100 个单位，分辨率 0.01°
#define COMMAND_HEADER 0x5AA5      // 两路共用的 6 字节输入帧头
#define STATUS_HEADER 0xAA55       // 20 字节状态帧的帧头
