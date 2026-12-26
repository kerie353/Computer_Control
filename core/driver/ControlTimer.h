#pragma once

#include <HardwareTimer.h>

class ControlTimer {
 public:
  void begin(uint32_t periodMs) {
    timer.setup(TIM1);
    timer.setOverflow(periodMs * 1000, MICROSEC_FORMAT);
    timer.attachInterrupt([this]() { ++ticks; });
    timer.resume();
  }

  bool pending() const {
    return ticks != handled;
  }

  bool takeTick() {
    const uint32_t current = ticks;
    if (current == handled) return false;
    handled = current;
    return true;
  }

 private:
  HardwareTimer timer;
  volatile uint32_t ticks = 0;
  uint32_t handled = 0;
};
