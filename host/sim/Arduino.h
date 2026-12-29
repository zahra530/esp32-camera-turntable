// A stand-in for the Arduino core, enough to compile and run the firmware's
// sequence logic on a laptop. Time is virtual: delay() advances a counter
// instead of blocking, and every pin write is recorded.

#pragma once

#include "config.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT 0

namespace sim {

struct PinEvent {
  int pin;
  int value;
  long long at_us;
};

struct State {
  std::vector<PinEvent> events;
  long long now_us = 0;
  int step_high_count = 0;
  int trigger_pulses = 0;
  int last_trigger_value = LOW;
  std::string serial_out;
  std::string serial_in;
  size_t serial_pos = 0;
};

inline State& state() {
  static State s;
  return s;
}

}  // namespace sim

inline void pinMode(int, int) {}
inline void digitalWrite(int pin, int value) {
  auto& s = sim::state();
  s.events.push_back({pin, value, s.now_us});
  if (pin == PIN_TRIGGER && value == HIGH) {
    s.trigger_pulses += 1;
  }
}
inline int digitalRead(int) { return LOW; }
inline void delay(unsigned long ms) { sim::state().now_us += (long long)ms * 1000; }
inline void delayMicroseconds(unsigned int us) { sim::state().now_us += us; }

// pulse width modulation used for the servo path
inline void ledcSetup(int, int, int) {}
inline void ledcAttachPin(int, int) {}
inline void ledcWrite(int, int) {}

template <typename T>
inline T constrain(T value, T low, T high) {
  return value < low ? low : (value > high ? high : value);
}

class SimSerial {
 public:
  void begin(unsigned long) {}
  int available() {
    auto& s = sim::state();
    return (int)(s.serial_in.size() - s.serial_pos);
  }
  int read() {
    auto& s = sim::state();
    return s.serial_pos < s.serial_in.size() ? s.serial_in[s.serial_pos++] : -1;
  }
  void print(const char* text) { sim::state().serial_out += text; }
  void println(const char* text) { sim::state().serial_out += text; sim::state().serial_out += "\n"; }
  void println() { sim::state().serial_out += "\n"; }
  void printf(const char* format, ...) {
    char buffer[512];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    sim::state().serial_out += buffer;
  }
  void write(const std::string& text) { sim::state().serial_out += text; }
};

inline SimSerial Serial;
