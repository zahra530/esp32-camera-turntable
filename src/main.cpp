// ESP32 turntable controller for a 360 degree camera rig.
//
// The rig rotates a camera in equal steps around a subject, stopping long
// enough at each step for the frame to be sharp, and firing the shutter once
// per step. One full revolution gives a set of overlapping frames that stitch
// into a panorama.
//
// Serial commands (115200 baud, newline terminated):
//   c        capture a full revolution
//   s <n>    step n positions (negative allowed), no capture
//   h        set the current position as zero
//   ?        report position and configuration
//
// See docs/how-it-works.md for the sequence and the timing choices.

#include <Arduino.h>

#include "config.h"

namespace {

struct Rig {
  float degrees_per_shot;
  long steps_per_shot;
  long position;          // steps from home, stepper mode only
  float angle;            // degrees from home, servo mode only
};

Rig rig;

float stepsPerRevolution() {
  return MOTOR_STEPS_PER_REV * MOTOR_MICROSTEPS * MOTOR_GEAR_RATIO;
}

void motorBegin() {
#if MOTOR_MODE == MOTOR_STEPPER
  pinMode(PIN_STEP, OUTPUT);
  pinMode(PIN_DIR, OUTPUT);
  pinMode(PIN_ENABLE, OUTPUT);
  digitalWrite(PIN_ENABLE, LOW);   // most drivers are enabled low
  digitalWrite(PIN_STEP, LOW);
  digitalWrite(PIN_DIR, LOW);
#else
  ledcSetup(0, SERVO_PWM_HZ, 16);
  ledcAttachPin(PIN_SERVO, 0);
  ledcWrite(0, 0);
#endif
}

void moveSteps(long steps) {
#if MOTOR_MODE == MOTOR_STEPPER
  digitalWrite(PIN_DIR, steps >= 0 ? HIGH : LOW);
  long remaining = labs(steps);
  while (remaining-- > 0) {
    digitalWrite(PIN_STEP, HIGH);
    delayMicroseconds(STEP_HALF_PERIOD_US);
    digitalWrite(PIN_STEP, LOW);
    delayMicroseconds(STEP_HALF_PERIOD_US);
  }
  rig.position += steps;
#else
  rig.angle += steps * rig.degrees_per_shot;
  while (rig.angle < 0) rig.angle += 360.0f;
  while (rig.angle >= 360.0f) rig.angle -= 360.0f;
  const float clamped = constrain(rig.angle, 0.0f, 180.0f);
  const int duty = (int)((SERVO_MIN_US + (SERVO_MAX_US - SERVO_MIN_US) * clamped / 180.0f)
                         / (1000000.0f / SERVO_PWM_HZ) * 65535.0f);
  ledcWrite(0, duty);
#endif
}

void fireShutter() {
  digitalWrite(PIN_LED, HIGH);
  digitalWrite(PIN_TRIGGER, HIGH);
  delay(TRIGGER_PULSE_MS);
  digitalWrite(PIN_TRIGGER, LOW);
  digitalWrite(PIN_LED, LOW);
  delay(POST_TRIGGER_MS);
}

void captureRevolution() {
  Serial.printf("capture: %d shots, %.2f degrees apart\n",
                SHOTS_PER_REVOLUTION, rig.degrees_per_shot);
  for (int shot = 0; shot < SHOTS_PER_REVOLUTION; ++shot) {
    delay(SETTLE_MS);
    fireShutter();
    Serial.printf("  shot %2d/%d at %.1f degrees\n", shot + 1, SHOTS_PER_REVOLUTION,
                  shot * rig.degrees_per_shot);
    moveSteps(rig.steps_per_shot);
  }
  // Finish the revolution so the next run starts from the same place.
  moveSteps((long)lroundf(stepsPerRevolution()) - rig.steps_per_shot * SHOTS_PER_REVOLUTION);
  rig.position = 0;
  Serial.println("capture: done, back at zero");
}

void report() {
  Serial.printf("shots/rev %d  degrees/shot %.2f  steps/shot %ld\n",
                SHOTS_PER_REVOLUTION, rig.degrees_per_shot, rig.steps_per_shot);
#if MOTOR_MODE == MOTOR_STEPPER
  Serial.printf("position %ld steps of %.0f\n", rig.position, stepsPerRevolution());
#else
  Serial.printf("angle %.1f degrees\n", rig.angle);
#endif
}

void handleLine(char *line) {
  switch (line[0]) {
    case 'c':
    case 'C':
      captureRevolution();
      break;
    case 's':
    case 'S': {
      long count = strtol(line + 1, nullptr, 10);
      moveSteps(count * rig.steps_per_shot);
      report();
      break;
    }
    case 'h':
    case 'H':
      rig.position = 0;
      rig.angle = 0.0f;
      Serial.println("home set");
      break;
    case '?':
      report();
      break;
    case '\0':
      break;
    default:
      Serial.println("commands: c capture, s <n> step, h home, ? status");
      break;
  }
}

}  // namespace

void setup() {
  Serial.begin(SERIAL_BAUD);
  pinMode(PIN_TRIGGER, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_TRIGGER, LOW);

  rig.degrees_per_shot = 360.0f / SHOTS_PER_REVOLUTION;
  rig.steps_per_shot = lroundf(stepsPerRevolution() / SHOTS_PER_REVOLUTION);
  rig.position = 0;
  rig.angle = 0.0f;

  motorBegin();
  Serial.println("turntable ready");
  report();
}

void loop() {
  static char buffer[LINE_BUFFER];
  static size_t length = 0;

  while (Serial.available() > 0) {
    const char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      buffer[length] = '\0';
      if (length > 0) handleLine(buffer);
      length = 0;
    } else if (length < LINE_BUFFER - 1) {
      buffer[length++] = c;
    }
  }
}
