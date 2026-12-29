# ESP32 camera turntable

A second-year university project: an ESP32 drives a turntable in equal steps around a subject, stops at each step, and fires a camera shutter, so one revolution gives the frames for a 360 degree panorama.

This repo is the rotation and capture logic: firmware in the Arduino framework, a build config that works with either a stepper driver or a servo, a serial command interface, and a host-side planner that checks the angles before anything is flashed.

The firmware is written for the rig's ESP32 and a stepper driver, with the pin assignment and motor settings kept in one config header so they can be matched to the board.

## The capture sequence

For each shot: let the rig settle, fire the shutter, wait for the camera to write the frame, rotate one step angle, repeat. After the last shot the rig finishes the revolution so the next run starts from the same place.

| Step | Default | Why |
| --- | ---: | --- |
| Settle before the shutter | 400 ms | a turntable rings for a moment after it stops, and a frame taken during that ring is blurred |
| Trigger pulse | 120 ms | long enough for a camera's remote input to register |
| Camera write time | 600 ms | cheap cameras are still writing when the next command arrives |
| Step spacing | 900 us per half step | sets the rotation speed; too fast and a stepper stalls |
| Shots per revolution | 24 | 15 degrees apart |

One revolution of 24 shots takes about 33 seconds with these defaults.

## Wiring

Default pin assignment, all of it in `include/config.h`.

| Signal | Pin | Notes |
| --- | --- | --- |
| Step | GPIO 26 | to the driver's STEP input |
| Direction | GPIO 27 | to the driver's DIR input |
| Enable | GPIO 25 | active low on most drivers |
| Servo signal | GPIO 13 | used instead of the three above when `MOTOR_MODE` is `MOTOR_SERVO` |
| Camera trigger | GPIO 32 | shutter or focus trigger, active high |
| Status LED | GPIO 2 | lit while the shutter line is held |

The firmware is built for a stepper by default: 200 full steps per motor revolution, 16 microsteps, gear ratio 1. For a servo, compile with `-DMOTOR_MODE=2` and set the pulse widths in the config. Both paths share the same sequence code, so the capture logic is identical either way.

## Serial commands

115200 baud, newline terminated:

| Command | Does |
| --- | --- |
| `c` | capture a full revolution |
| `s <n>` | step n positions without capturing (negative goes backwards) |
| `h` | set the current position as zero |
| `?` | report position and configuration |

## Plan the angles first

The planner works out whether the frames will actually meet, before you spend a minute watching a rig turn.

```
$ python3 host/turntable_plan.py --shots 24 --fov 60
24 shots, 15.00 degrees apart
133 motor steps per shot, 3200 per revolution
overlap 45.0 degrees per pair (covered)
drift after one revolution -0.90 degrees (the firmware corrects this at the end)
1.36 s per shot, 32.6 s for a revolution
```

Three things it catches that are easy to get wrong:

- **Gaps.** A 10 degree lens at 24 shots leaves 5 degrees of nothing between frames. The planner says `GAPS` instead of letting you discover it at the stitching stage.
- **Drift.** 3200 steps does not divide by 24, so 133 steps per shot lands 8 steps (0.9 degrees) short of a full revolution. The firmware ends each run with a corrective move so the error does not accumulate across runs.
- **Time.** The same numbers that decide overlap also decide how long a capture takes.

## Build and run

```bash
pip install platformio          # or use the PlatformIO IDE extension
pio run                         # compile the firmware
pio run -t upload               # flash the board
pio device monitor              # 115200 baud, then send "c"
```

Host-side tests need nothing but Python:

```bash
python3 -m unittest discover -s host -v
```

15 tests cover the angle maths, overlap and gap detection, step rounding and drift, cycle timing, and the invalid plans that should be refused (one shot, a zero field of view, a motor that cannot resolve the angle).

The firmware's sequence logic is also run on a laptop, compiled against a stand-in for the Arduino API that records pin writes and keeps a virtual clock:

```bash
g++ -std=c++17 -I host/sim -I include -o /tmp/turntable_sim host/sim/test_sequence.cpp
/tmp/turntable_sim
```

That checks the things that are easy to get wrong in the sequence and invisible on a desk: one shutter pulse per shot, exactly one revolution of step pulses including the corrective move, the direction pin for a backwards step, and the help line for an unknown command. It checks the logic, not the board.

## What it does not do

- It does not stitch. The frames go to whatever stitcher you use afterwards; the rig's job is to make sure they overlap enough for that to work.
- It does not talk to the camera beyond a trigger pulse, so exposure and focus are set on the camera before the run starts.
- The firmware has no closed-loop feedback: if the turntable slips, the rig does not know. A hall sensor or an encoder on the shaft is the next step, and the planner's drift number is what that feedback would remove.
