// Build-time configuration for the turntable controller.
//
// The pin numbers are the reference wiring for a bare ESP32 dev board. Change
// them to match your own board before flashing; nothing here is fixed by the
// firmware.

#pragma once

// ---- motor ---------------------------------------------------------------
// MOTOR_STEPPER: step/direction driver (A4988, DRV8825, TB6600 ...)
// MOTOR_SERVO:   hobby servo or any PWM angle input
#define MOTOR_STEPPER 1
#define MOTOR_SERVO 2

#ifndef MOTOR_MODE
#define MOTOR_MODE MOTOR_STEPPER
#endif

// Stepper: full steps per motor revolution and microstep setting on the driver.
#define MOTOR_STEPS_PER_REV 200      // 1.8 degree motor
#define MOTOR_MICROSTEPS 16
#define MOTOR_GEAR_RATIO 1.0f        // turntable turns per motor turn

// Servo: pulse width in microseconds for 0 and 180 degrees.
#define SERVO_MIN_US 500
#define SERVO_MAX_US 2500
#define SERVO_PWM_HZ 50

// ---- pins ----------------------------------------------------------------
#define PIN_STEP 26
#define PIN_DIR 27
#define PIN_ENABLE 25
#define PIN_SERVO 13
#define PIN_TRIGGER 32       // camera shutter / focus trigger
#define PIN_LED 2

// ---- capture sequence ----------------------------------------------------
#define SHOTS_PER_REVOLUTION 24      // 15 degrees between shots
#define SETTLE_MS 400                // let the rig stop vibrating before the shutter
#define TRIGGER_PULSE_MS 120         // how long the trigger line is held
#define POST_TRIGGER_MS 600          // time for the camera to write the frame
#define STEP_HALF_PERIOD_US 900      // step pulse spacing: sets the rotation speed

// ---- serial --------------------------------------------------------------
#define SERIAL_BAUD 115200
#define LINE_BUFFER 64
