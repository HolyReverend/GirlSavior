"""Regression cases for scoring an asynchronous two-gallery crossing."""
import unittest

import CheckPassage61 as checks


def sample(frame, station):
    row = {name: -1 for name in checks.COUNTERS}
    row.update({name: 5 for name in checks.TIMINGS})
    row.update(frame=frame, elapsed_ms=frame * 1000, station_cm=station, gc_count=0, gc_wall_ms=0)
    return row


class TimingTests(unittest.TestCase):
    def score(self, mid_open=2, clear=4, ready=1, direction="out"):
        rows = [sample(index, position) for index, position in
                enumerate((-100, 100, 2400, 4000, 4800, 5300, 5700))]
        if direction == "in":
            for row in rows:
                row["station_cm"] = 4800 - row["station_cm"]
        events = {name: {"frame": frame, "seconds": frame} for name, frame in
                  (("cross", 1), ("return", 0), ("lane", 1), ("oldReleased", 2),
                   ("midOpen", mid_open), ("ready", ready), ("clear", clear),
                   ("camp", 6), ("gameplay", 6))}
        leg = {"events": events, "direction": direction}
        checks.summarize_leg(leg, rows, {
            "control_ms": 3500, "return_ms": 3600,
            "control_midpoint_ms": 1500, "return_midpoint_ms": 1600,
        })
        return leg

    def test_release_before_arrival(self):
        leg = self.score()
        self.assertEqual(leg["measured_lane_ms"], 3500)
        self.assertEqual(leg["readiness"]["result"], "hit")
        self.assertEqual(leg["whole"]["sampled_frames"], 6)

    def test_full_capsule_cannot_grant_extra_time(self):
        self.assertEqual(self.score(clear=4.1)["readiness"]["result"], "miss")

    def test_late_midpoint_cannot_be_hidden_by_early_far_gate(self):
        self.assertEqual(self.score(mid_open=2.1)["readiness"]["result"], "miss")

    def test_reverse_has_its_own_control(self):
        score = self.score(clear=4.05, direction="in")["readiness"]
        self.assertFalse(score["inbound_symmetric_proxy"])
        self.assertEqual(score["result"], "hit")

    def test_late_readiness_or_incomplete_events(self):
        self.assertEqual(self.score(ready=5)["readiness"]["result"], "miss")
        self.assertEqual(checks.readiness({}, 4, "in")["result"], "miss")
        self.assertEqual(checks.readiness({}, None, "out")["result"], "unscored")

    def test_fname_casing_and_frame_limits(self):
        legs = checks.parse_trace("Passage61 id=123 leg=out event=Clear seconds=5 frame=1 station=42")
        self.assertIn("clear", legs[0]["events"])
        stats = checks.timing_stats([5.] * 99 + [33.2])
        self.assertEqual(stats["p99_ms"], 5.)
        self.assertEqual(stats["over_33_33_ms"], 0)
        self.assertAlmostEqual(stats["low_1pct_fps"], 1000 / 33.2)


if __name__ == "__main__":
    unittest.main()
