#pragma once

#include <Arduino.h>
#include "ControlTimer.h"
#include "config.h"
#include <math.h>

class SerialDriver {
 public:
  enum class Command : uint8_t { None, Stop = 1, TargetAngle = 3 };

  // 主控状态使用实际单位，发送时再转换为整数。
  struct MotorStatus {
    bool running;
    float target;
    float angle;
    int16_t pwm;
  };

  struct Status {
    uint32_t timeMs;
    bool stopped;
    MotorStatus a;
    MotorStatus b;
  };

  void begin(uint32_t now) {
    Serial.begin(HOST_BAUD_RATE);
    radar.begin(kConfig.mainControl.radarBaudRate);
    lastReport = now;
  }

  // 两路使用同一帧格式，按通道选择串口和独立的接收缓冲区。
  void readInput(MotorId id, Status& state, const ControlTimer& timer) {
    const bool host = id == MotorId::A;
    auto& input = host ? inputA : inputB;
    auto& channel = host ? state.a : state.b;
    float angle = 0;
    const Command command = input.read(host ? Serial : radar, angle, timer);

    // 角度帧只更新本路给定值。两帧之间保持上次给定值。
    if (command == Command::TargetAngle) {
      if (host) state.stopped = false;
      if (state.stopped) return;
      channel.target = angle;
      channel.running = true;
    } else if (command == Command::Stop) {
      channel.running = false;
      if (host) {
        state.stopped = true;
        state.b.running = false;
      }
    }
  }

  void report(const Status& status) {
    if (status.timeMs - lastReport < kConfig.mainControl.reportMs) return;
    lastReport = status.timeMs;
    if (sent != sizeof(frame)) return;

    frame.timeMs = status.timeMs;
    frame.target = encodeAngle(status.a.target);
    frame.targetB = encodeAngle(status.b.target);
    frame.angleA = encodeAngle(status.a.angle);
    frame.angleB = encodeAngle(status.b.angle);
    frame.pwmA = status.a.pwm;
    frame.pwmB = status.b.pwm;
    // 位 1 表示运行，位 3 表示双路硬件，位 2、4 分别表示 A、B 已启动。
    frame.flags = (!status.stopped << 1) | (status.a.running << 2) |
                  (1 << 3) | (status.b.running << 4);
    frame.check = checksum(reinterpret_cast<const uint8_t*>(&frame), sizeof(frame) - 1);
    sent = 0;
  }

  void send() {
    if (sent == sizeof(frame)) return;
    const size_t space = Serial.availableForWrite();
    const auto* bytes = reinterpret_cast<const uint8_t*>(&frame);
    if (space) sent += Serial.write(bytes + sent, min(space, sizeof(frame) - sent));
  }

 private:
  // 小端序。角度为一圈内的百分之一度，指令值为带符号的百分之一度或度/秒。
  struct __attribute__((packed)) StatusFrame {
    uint16_t header = STATUS_HEADER;
    uint32_t timeMs;
    uint16_t target, targetB, angleA, angleB;
    int16_t pwmA, pwmB;
    uint8_t flags, check;
  };

  static uint16_t encodeAngle(float angle) {
    long value = lroundf(fmodf(angle, 360.0f) * TELEMETRY_SCALE);
    const long turn = 360L * TELEMETRY_SCALE;
    return (value + turn) % turn;
  }

  static uint8_t checksum(const uint8_t* bytes, size_t count) {
    uint8_t sum = 0;
    for (size_t i = 0; i < count; ++i) sum += bytes[i];
    return sum;
  }

  // 两路输入均为 6 字节，状态帧为 20 字节。校验为前面各字节之和的低 8 位。
  struct Input {
    uint8_t data[6];
    size_t length = 0;

    Command read(Stream& port, float& value, const ControlTimer& timer) {
      while (port.available() && !timer.pending()) {
        const uint8_t byte = port.read();
        if (length == 1 && byte != (COMMAND_HEADER >> 8)) length = 0;
        if (length == 0 && byte != (COMMAND_HEADER & 0xff)) continue;
        data[length++] = byte;
        if (length != sizeof(data)) continue;
        length = 0;
        if (checksum(data, sizeof(data) - 1) != data[5]) continue;
        const int16_t raw = int16_t(data[3] | (data[4] << 8));
        value = raw / float(TELEMETRY_SCALE);
        return Command(data[2]);
      }
      return Command::None;
    }
  };

  Uart radar{kConfig.pins.radarRx, kConfig.pins.radarTx};
  Input inputA;
  Input inputB;
  uint32_t lastReport = 0;
  StatusFrame frame{};
  size_t sent = sizeof(frame);
};
