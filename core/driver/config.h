#pragma once

#include <stdint.h>
#if defined(ARDUINO_ARCH_STM32)
#include <Arduino.h>

struct MotorPins {
  uint32_t pwm, direction1, direction2, encoderA, encoderB;
};

struct PinConfig {
  MotorPins motorA{PA6, PB12, PB13, PB6, PB7};  // TIM3_CH1、TIM4 编码器
  MotorPins motorB{PA7_ALT1, PB14, PB15, PA0, PA1};  // PA7 选 TIM3_CH2；TIM2 编码器
  uint32_t standby{PB5};
};
#else

// 配置时直接修改对应字段右侧的数值。
struct PinConfig {
  uint8_t encoderA{2};    // 编码器黄线
  uint8_t encoderB{3};    // 编码器绿线
  uint8_t standby{4};     // TB6612 STBY
  uint8_t pwm{5};         // TB6612 PWMA
  uint8_t direction1{7};  // TB6612 AIN1
  uint8_t direction2{8};  // TB6612 AIN2
};

#endif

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
#if defined(ARDUINO_ARCH_STM32)
  MotorConfig motorA{11, 78.0f, 35.0f};  // 当前实机的 PPR、减速比和上电占空比
  bool enableMotorB{false};              // 接入第二台电机后改为 true
  MotorConfig motorB{};  // 按 B 的实物修改 PPR 和减速比
  uint32_t pwmFrequencyHz{20000};
#else
  MotorConfig motor;
#endif
  TelemetryConfig telemetry;
};

constexpr ProjectConfig kConfig{};
