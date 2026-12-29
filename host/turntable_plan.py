"""Work out the rotation plan before flashing the rig.

Given how many shots you want, the camera's horizontal field of view and the
motor's steps per revolution, this prints the angle of every shot, how much the
frames overlap, whether the set actually covers 360 degrees, and how long a
revolution will take.

    python3 host/turntable_plan.py --shots 24 --fov 60
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass


@dataclass(frozen=True)
class Plan:
    shots: int
    fov: float
    steps_per_rev: int
    settle_ms: int
    trigger_ms: int
    post_trigger_ms: int
    step_half_period_us: int

    @property
    def degrees_per_shot(self) -> float:
        return 360.0 / self.shots

    @property
    def steps_per_shot(self) -> int:
        return round(self.steps_per_rev / self.shots)

    @property
    def overlap(self) -> float:
        """Degrees two neighbouring frames share. Negative means a gap."""
        return self.fov - self.degrees_per_shot

    @property
    def covers_full_circle(self) -> bool:
        return self.overlap >= 0

    @property
    def rotation_error(self) -> float:
        """Drift left over after a whole revolution, in degrees.

        steps_per_shot is a whole number, so the rig rarely lands exactly back
        at zero. This is how far off it ends up, which is why the firmware
        finishes the revolution with a corrective move.
        """
        return (self.steps_per_shot * self.shots - self.steps_per_rev) / self.steps_per_rev * 360.0

    @property
    def step_time_ms(self) -> float:
        return self.steps_per_shot * 2 * self.step_half_period_us / 1000.0

    @property
    def seconds_per_shot(self) -> float:
        return (self.settle_ms + self.trigger_ms + self.post_trigger_ms + self.step_time_ms) / 1000.0

    @property
    def revolution_seconds(self) -> float:
        return self.seconds_per_shot * self.shots

    def angles(self) -> list[float]:
        return [round(i * self.degrees_per_shot, 3) for i in range(self.shots)]

    def validate(self) -> None:
        if self.shots < 2:
            raise ValueError("a panorama needs at least two shots")
        if self.fov <= 0:
            raise ValueError("field of view must be positive")
        if self.steps_per_shot < 1:
            raise ValueError("the motor cannot resolve that many shots per revolution")


def format_plan(plan: Plan) -> str:
    plan.validate()
    lines = [
        f"{plan.shots} shots, {plan.degrees_per_shot:.2f} degrees apart",
        f"{plan.steps_per_shot} motor steps per shot, {plan.steps_per_rev} per revolution",
        f"overlap {plan.overlap:.1f} degrees per pair "
        f"({'covered' if plan.covers_full_circle else 'GAPS - frames will not meet'})",
        f"drift after one revolution {plan.rotation_error:+.2f} degrees "
        "(the firmware corrects this at the end)",
        f"{plan.seconds_per_shot:.2f} s per shot, {plan.revolution_seconds:.1f} s for a revolution",
        "",
        "shot  angle",
    ]
    lines += [f"{i + 1:4d}  {angle:6.1f}" for i, angle in enumerate(plan.angles())]
    return "\n".join(lines)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--shots", type=int, default=24)
    parser.add_argument("--fov", type=float, default=60.0, help="camera horizontal field of view")
    parser.add_argument("--steps-per-rev", type=int, default=3200)
    parser.add_argument("--settle", type=int, default=400, help="milliseconds to let the rig settle")
    parser.add_argument("--trigger", type=int, default=120, help="trigger pulse, milliseconds")
    parser.add_argument("--post-trigger", type=int, default=600, help="camera write time, milliseconds")
    parser.add_argument("--step-half-period-us", type=int, default=900)
    args = parser.parse_args()

    plan = Plan(args.shots, args.fov, args.steps_per_rev, args.settle,
                args.trigger, args.post_trigger, args.step_half_period_us)
    print(format_plan(plan))


if __name__ == "__main__":
    main()
