# How the turntable works

## The problem

A 360 degree panorama needs frames taken all the way around a subject, with enough overlap that the stitcher can find matching features between neighbours. The camera cannot move by hand: the angles have to be exact and repeatable, or the panorama drifts and the seams show.

The rig solves the repeatability. The ESP32 turns the table by a fixed number of motor steps, stops, fires the shutter, and does it again until it has been all the way around.

## The sequence in detail

```
for each shot:
    wait SETTLE_MS              the table must be still
    hold the trigger high       for TRIGGER_PULSE_MS
    wait POST_TRIGGER_MS        the camera must finish writing
    rotate one step angle       steps_per_shot pulses on the step pin
finish the revolution           a corrective move back to zero
```

Two of those waits are the difference between a usable rig and a frustrating one.

**Settle.** A turntable with any mass in it does not stop dead. The motor stops, the table keeps going for a moment, and the camera sees the result as motion blur at the edges of the frame. 400 ms is a starting point; heavier rigs need more, and the way to find the right number is to take one shot at 100, 200, 400 and 800 ms and look at the sharpness at the edge of the frame.

**Write time.** Many cameras accept the next trigger before they have finished saving the previous frame. Firing early loses a shot silently, which shows up much later as a gap in the panorama. The wait costs a fraction of a second per shot and removes a whole class of mystery.

## Angles, overlap and the lens

Spacing between shots is 360 degrees divided by the number of shots. Overlap is the camera's horizontal field of view minus that spacing:

- 24 shots, 60 degree lens: 15 degrees apart, 45 degrees of overlap. Comfortable.
- 24 shots, 10 degree lens: 15 degrees apart, minus 5 degrees of overlap. Five degrees of the circle are never photographed, and no stitcher can invent them.

A stitcher needs roughly a third of a frame of overlap to match features reliably, so the field of view has to be at least 1.5 times the spacing. The planner applies that arithmetic rather than trusting a guess.

## Steps, resolution and drift

A stepper moves in whole steps, so the angle per shot is rounded to the nearest step:

```
steps_per_shot = round(steps_per_revolution / shots)
```

With 200 full steps, 16 microsteps and no gearing there are 3200 steps per revolution. Divide by 24 shots and you get 133.33, which rounds to 133. Twenty-four shots at 133 steps is 3192 steps, eight steps short of a revolution: the rig ends 0.9 degrees away from where it started.

That error is small once, and it is not small if it accumulates. Each run therefore finishes with a corrective move of `steps_per_revolution - steps_per_shot * shots`, so the next run starts from the same physical place. Choosing a number of shots that divides the step count exactly (25 shots at 3200 steps, for example) removes the correction altogether.

## Rotation speed

Each step is a pulse: high for half a period, low for half a period, with the half period set by `STEP_HALF_PERIOD_US`. At 900 us the rig turns slowly enough that a small stepper does not stall or lose steps.

Faster is not better here. A stalled stepper does not report an error; it just stops turning while the firmware keeps counting, and every frame after that is taken from the wrong angle.

## What the firmware cannot know

There is no feedback loop. The firmware counts steps it has sent, not steps the table has actually taken. If the coupling slips, the frames are wrong and nothing says so. That is the honest limit of this design, and the fix is a sensor: a hall effect sensor and a magnet on the shaft to home once per revolution, or an encoder for continuous position. With either one, the rig can correct itself instead of trusting its own counting.

## Checking the logic

Two things are worth checking before the rig turns: the angles, and the sequence.

The angles are the planner's job, and its tests cover the arithmetic end to end: overlap, gap detection, step rounding, the drift left over after a revolution, and the timing that follows from all of it.

The sequence is checked by compiling the firmware against a stand-in for the Arduino API and running it on a laptop. The stand-in records every pin write and keeps a virtual clock, so a full capture can be replayed in milliseconds instead of 33 seconds. What that catches is the class of mistake that is invisible on a desk: a shutter pulse that fires before the table has stopped, a rotation that misses its corrective move and drifts a little further every run, a direction pin that stays high when the rig is asked to step backwards.

What it cannot catch is anything that depends on the physical rig: whether the settle time is long enough for that mass, whether the stepper stalls at that pulse spacing, whether the coupling slips. Those are measured on the bench, one variable at a time, and the first two numbers to tune are `SETTLE_MS` and `STEP_HALF_PERIOD_US`.
