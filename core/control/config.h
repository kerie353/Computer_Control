#pragma once

#include <stdint.h>

// 配置时直接修改对应字段右侧的数值。
struct PinConfig {
  uint8_t encoderA{2};    // 编码器黄线
  uint8_t encoderB{3};    // 编码器绿线
  uint8_t standby{4};     // TB6612 STBY
  uint8_t pwm{5};         // TB6612 PWMA
  uint8_t direction1{7};  // TB6612 AIN1
  uint8_t direction2{8};  // TB6612 AIN2
};

struct MotorConfig {
  uint16_t encoderPulsesPerMotorTurn{11};  // 电机轴每圈的单路脉冲数
  float gearboxRatio{78.0f};               // 电机轴转数 / 输出轴转数
  float initialDutyPercent{0.0f};         // 上电占空比，范围 -100 到 100，0 为停机
};

struct TelemetryConfig {
  unsigned long baudRate{115200};    // 串口波特率
  unsigned long samplePeriodMs{200};  // 角度记录周期，毫秒
};

struct ProjectConfig {
  PinConfig pins;
  MotorConfig motor;
  TelemetryConfig telemetry;
};

constexpr ProjectConfig kConfig{};
