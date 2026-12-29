// Runs the firmware's own setup() and loop() against the stub Arduino layer and
// checks the sequence it produces: how many shutter pulses, how many step
// pulses, and whether it finishes back where it started.
//
// Build and run (from the repo root):
//   g++ -std=c++17 -I host/sim -I include -o /tmp/turntable_sim host/sim/test_sequence.cpp
//   /tmp/turntable_sim

#include <cstdio>
#include <string>

#include "Arduino.h"

// The firmware, compiled as-is.
#include "../../src/main.cpp"

namespace {

int countEdges(int pin, int value) {
  int total = 0;
  for (const auto& event : sim::state().events) {
    if (event.pin == pin && event.value == value) total++;
  }
  return total;
}

void runCommand(const std::string& command) {
  sim::state().serial_in += command;
  for (int i = 0; i < 200000; ++i) {
    loop();
    if (sim::state().serial_pos >= sim::state().serial_in.size()) break;
  }
}

int failures = 0;

void check(bool condition, const std::string& what) {
  if (condition) {
    std::printf("  ok    %s\n", what.c_str());
  } else {
    std::printf("  FAIL  %s\n", what.c_str());
    failures++;
  }
}

}  // namespace

int main() {
  setup();
  std::printf("after setup: %s\n", sim::state().serial_out.c_str());

  // --- one revolution ----------------------------------------------------
  sim::state().events.clear();
  sim::state().serial_out.clear();
  runCommand("c\n");

  const int shots = countEdges(PIN_TRIGGER, HIGH);
  const int step_pulses = countEdges(PIN_STEP, HIGH);
  const long expected_steps_per_shot = lroundf(3200.0f / SHOTS_PER_REVOLUTION);
  const long expected_total = expected_steps_per_shot * SHOTS_PER_REVOLUTION
                              + (3200 - expected_steps_per_shot * SHOTS_PER_REVOLUTION);

  std::printf("\ncapture:\n%s\n", sim::state().serial_out.c_str());
  std::printf("trigger pulses %d, step pulses %d, virtual time %.1f s\n",
              shots, step_pulses, sim::state().now_us / 1e6);

  std::printf("\nchecks:\n");
  check(shots == SHOTS_PER_REVOLUTION, "one shutter pulse per shot");
  check(step_pulses == (int)expected_total, "steps issued equal a full revolution");
  check(3200 - expected_steps_per_shot * SHOTS_PER_REVOLUTION == 8,
        "the corrective move is the 8 steps the rounding loses");
  check(sim::state().now_us > 30LL * 1000 * 1000, "a revolution takes at least 30 seconds");

  // --- single step command ----------------------------------------------
  sim::state().events.clear();
  sim::state().serial_out.clear();
  runCommand("s 1\n");
  check(countEdges(PIN_STEP, HIGH) == (int)expected_steps_per_shot, "s 1 issues one shot's steps");
  check(countEdges(PIN_TRIGGER, HIGH) == 0, "s 1 does not fire the shutter");

  // --- backwards --------------------------------------------------------
  sim::state().events.clear();
  runCommand("s -1\n");
  bool saw_direction_low = false;
  for (const auto& event : sim::state().events) {
    if (event.pin == PIN_DIR && event.value == LOW) saw_direction_low = true;
  }
  check(saw_direction_low, "s -1 drives the direction pin low");

  // --- unknown command --------------------------------------------------
  sim::state().serial_out.clear();
  runCommand("z\n");
  check(sim::state().serial_out.find("commands:") != std::string::npos,
        "an unknown command prints the help line");

  std::printf("\n%s\n", failures == 0 ? "all checks passed" : "FAILURES");
  return failures == 0 ? 0 : 1;
}
