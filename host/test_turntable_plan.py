"""Tests for the rotation planner. Run with: python3 -m unittest discover -s host"""

from __future__ import annotations

import unittest

from turntable_plan import Plan, format_plan


def plan(**overrides):
    settings = dict(shots=24, fov=60.0, steps_per_rev=3200, settle_ms=400,
                    trigger_ms=120, post_trigger_ms=600, step_half_period_us=900)
    settings.update(overrides)
    return Plan(**settings)


class GeometryTests(unittest.TestCase):
    def test_angles_divide_the_circle(self):
        self.assertEqual(plan().degrees_per_shot, 15.0)
        self.assertEqual(plan(shots=36).degrees_per_shot, 10.0)

    def test_shot_angles_start_at_zero_and_stop_before_a_full_turn(self):
        angles = plan(shots=8).angles()
        self.assertEqual(angles, [0.0, 45.0, 90.0, 135.0, 180.0, 225.0, 270.0, 315.0])

    def test_overlap_is_fov_minus_spacing(self):
        self.assertEqual(plan(shots=24, fov=60).overlap, 45.0)

    def test_a_narrow_lens_leaves_gaps(self):
        self.assertFalse(plan(shots=24, fov=10).covers_full_circle)
        self.assertLess(plan(shots=24, fov=10).overlap, 0)

    def test_wide_lens_covers_the_circle(self):
        self.assertTrue(plan(shots=12, fov=40).covers_full_circle)

    def test_steps_per_shot_rounds_to_a_whole_step(self):
        self.assertEqual(plan(shots=24, steps_per_rev=3200).steps_per_shot, 133)

    def test_drift_is_reported_not_hidden(self):
        # 133 steps x 24 shots = 3192, eight steps short of a revolution
        drift = plan(shots=24, steps_per_rev=3200).rotation_error
        self.assertAlmostEqual(drift, -0.9, places=3)

    def test_an_evenly_divisible_motor_has_no_drift(self):
        self.assertEqual(plan(shots=25, steps_per_rev=3200).rotation_error, 0.0)


class TimingTests(unittest.TestCase):
    def test_cycle_time_adds_settle_trigger_write_and_rotation(self):
        p = plan(shots=24, steps_per_rev=3200)
        # 133 steps x 2 x 900 us = 239.4 ms of rotation
        self.assertAlmostEqual(p.step_time_ms, 239.4, places=1)
        self.assertAlmostEqual(p.seconds_per_shot, 1.3594, places=3)

    def test_revolution_time_scales_with_shots(self):
        self.assertAlmostEqual(plan(shots=24).revolution_seconds, 32.6, places=1)
        self.assertGreater(plan(shots=36).revolution_seconds, plan(shots=24).revolution_seconds)

    def test_faster_stepping_shortens_the_run(self):
        slow = plan(step_half_period_us=1600).revolution_seconds
        fast = plan(step_half_period_us=400).revolution_seconds
        self.assertLess(fast, slow)


class ValidationTests(unittest.TestCase):
    def test_one_shot_is_not_a_panorama(self):
        with self.assertRaises(ValueError):
            plan(shots=1).validate()

    def test_zero_field_of_view_is_rejected(self):
        with self.assertRaises(ValueError):
            plan(fov=0).validate()

    def test_motor_that_cannot_resolve_the_angle_is_rejected(self):
        with self.assertRaises(ValueError):
            plan(shots=24, steps_per_rev=8).validate()

    def test_report_says_so_when_there_are_gaps(self):
        report = format_plan(plan(shots=24, fov=10))
        self.assertIn("GAPS", report)
        self.assertIn("shot  angle", report)


if __name__ == "__main__":
    unittest.main()
