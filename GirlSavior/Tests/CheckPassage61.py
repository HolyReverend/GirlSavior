"""Summarize Step 61 capture directories using Python's standard library."""

import argparse
import csv
import json
import math
import re
import statistics
from collections import defaultdict
from pathlib import Path


SECTIONS = {
    "out": (
        ("prefetch", "cross"), ("cross", "geometry"), ("geometry", "resident"),
        ("resident", "registered"), ("registered", "nav"), ("nav", "ready"),
        ("cross", "approach"), ("cross", "midOpen"), ("midOpen", "midCross"),
        ("approach", "clear"), ("clear", "heroInside"), ("heroInside", "frontOpen"),
        ("frontOpen", "commit"), ("commit", "gameplay"),
        ("heroInside", "sealed"), ("sealed", "frontOpen"), ("releaseRequest", "oldReleased"),
        ("cross", "oldReleased"),
    ),
    "in": (
        ("return", "swap"), ("return", "lane"), ("lane", "midOpen"),
        ("midOpen", "midCross"), ("lane", "approach"), ("approach", "ready"),
        ("return", "resident"), ("resident", "ready"),
        ("approach", "clear"), ("clear", "camp"), ("heroInside", "sealed"),
        ("releaseRequest", "oldReleased"), ("return", "oldReleased"),
    ),
}
TIMINGS = ("interval_ms", "game_ms", "render_ms", "rhi_ms", "gpu_ms")
COUNTERS = (
    "private_bytes", "vram_used_bytes", "vram_budget_bytes", "streaming_handles",
    "loaded_streaming_levels", "actor_count", "active_pso_precompiles",
)


def normalize_id(transition_id):
    return transition_id.replace("-", "").lower()


def parse_trace(log):
    legs = {}
    for match in re.finditer(r"\bPassage61 (id=[^\r\n]+)", log):
        fields = dict(re.findall(r"(\w+)=([^\s]+)", match[1]))
        direction = fields.pop("leg")
        key = (normalize_id(fields.pop("id")), direction)
        leg = legs.setdefault(key, {"id": key[0], "direction": direction, "events": {}})
        if "event" in fields:
            # FName can inherit casing from the engine's first use of a name.
            name = fields["event"]
            event = next((item for pair in SECTIONS[direction] for item in pair
                          if item.lower() == name.lower()), name)
            leg["events"][event] = {
                "seconds": float(fields["seconds"]),
                "frame": int(fields["frame"]),
                "station_cm": float(fields["station"]),
            }
        else:
            leg.update(fields)
    return list(legs.values())


def read_frames(stream):
    for row in csv.DictReader(stream):
        yield {
            key: normalize_id(value) if key == "transition_id" else
            int(value) if key in ("frame", "phase", "gc_count", *COUNTERS) else float(value)
            for key, value in row.items()
        }


def station_crossing_ms(rows, target, increasing):
    """Return a timestamp only when consecutive samples bracket the plane."""
    for before, after in zip(rows, rows[1:]):
        start, end = before["station_cm"], after["station_cm"]
        crossed = start <= target <= end if increasing else end <= target <= start
        if crossed and start != end:
            fraction = (target - start) / (end - start)
            return before["elapsed_ms"] + fraction * (after["elapsed_ms"] - before["elapsed_ms"])
    return None


def travel_ms(rows, direction):
    increasing = direction == "out"
    near, far = (0, 4800) if increasing else (4800, 0)
    start = station_crossing_ms(rows, near, increasing)
    if start is None:
        return None
    for index in range(len(rows) - 1):
        if rows[index + 1]["elapsed_ms"] < start:
            continue
        end = station_crossing_ms(rows[index:index + 2], far, increasing)
        if end is not None and end >= start:
            return end - start
    return None


def outbound_midpoint_ms(rows):
    start = station_crossing_ms(rows, 0, True)
    midpoint = station_crossing_ms(rows, 2400, True)
    if start is not None and midpoint is not None and midpoint >= start:
        return midpoint - start
    return None


def timing_stats(values):
    if not values:
        return None
    sorted_values = sorted(values)
    count = len(values)
    mean = statistics.fmean(values)
    tail = sorted_values[-math.ceil(count * 0.01):]
    return {
        "count": count, "mean_ms": mean, "mean_fps": 1000 / mean,
        "p95_ms": sorted_values[math.ceil(count * 0.95) - 1],
        "p99_ms": sorted_values[math.ceil(count * 0.99) - 1],
        "low_1pct_fps": 1000 / statistics.fmean(tail),
        "max_ms": sorted_values[-1],
        "over_25_ms": sum(value > 25 for value in values),
        "over_33_ms": sum(value > 33 for value in values),
        "over_33_33_ms": sum(value > 33.33 for value in values),
        "over_50_ms": sum(value > 50 for value in values),
    }


def frame_stats(rows):
    result = {
        key: timing_stats([row[key] for row in rows if row[key] > 0])
        for key in TIMINGS
    }
    for key in COUNTERS:
        sampled = [row for row in rows if row[key] >= 0]
        result[key] = None
        if sampled:
            peak = max(sampled, key=lambda row: row[key])
            result[key] = {
                "count": len(sampled), "first": sampled[0][key], "last": sampled[-1][key],
                "peak": peak[key], "peak_frame": peak["frame"],
            }
    result["gc_count"] = sum(row["gc_count"] for row in rows)
    result["gc_wall_ms"] = sum(row["gc_wall_ms"] for row in rows)
    result["sampled_frames"] = len(rows)
    return result


def summarize_leg(leg, rows, control):
    direction = leg["direction"]
    events = leg["events"]
    inbound_control = direction == "in" and control.get("return_ms") is not None
    control_ms = control.get("return_ms" if inbound_control else "control_ms")
    begin = "cross" if direction == "out" else "return"
    lane_start = begin if direction == "out" else "lane"
    if begin not in events:
        raise ValueError(f"{begin} missing for {leg['id']}")
    start_frame = events[begin]["frame"]
    end_frame = events.get("gameplay" if direction == "out" else "camp", {}).get("frame", rows[-1]["frame"])
    # The ticket starts after the entire capsule clears the threshold. Include approach
    # samples and interpolate from the plane, otherwise the capsule grants extra lead.
    first_lane_frame = max((row["frame"] for row in rows
                            if row["frame"] <= events.get(lane_start, events[begin])["frame"]
                            and (row["station_cm"] <= 0 if direction == "out" else row["station_cm"] >= 4800)),
                           default=start_frame - 1)
    lane = [row for row in rows if first_lane_frame <= row["frame"] <= end_frame]
    leg["whole"] = frame_stats([row for row in rows if start_frame <= row["frame"] <= end_frame + 1])
    # The logger on the frozen candidate used zero as both a valid bootstrap
    # frame and the default. Only a strictly earlier time at the same frame
    # indicates a deferred frame-zero prefetch record.
    if direction == "out" and "prefetch" in events:
        request = events["prefetch"]
        if request["frame"] == start_frame and request["seconds"] < events[begin]["seconds"]:
            request["frame"] = 0
            request["bootstrap_frame"] = True
    leg["measured_lane_ms"] = travel_ms(lane, direction)
    leg["sections"] = {}
    for first, last in SECTIONS[direction]:
        if first not in events or last not in events:
            leg["sections"][f"{first}:{last}"] = None
            continue
        start, end = events[first], events[last]
        leg["sections"][f"{first}:{last}"] = {
            "signed_ms": (end["seconds"] - start["seconds"]) * 1000,
            "frames": frame_stats([row for row in rows if start["frame"] <= row["frame"] <= end["frame"]]),
        }

    leg["missing_events"] = sorted({event for pair in SECTIONS[direction] for event in pair} - events.keys())
    score_origin = events.get(lane_start, events[begin])
    anchor = next((row for row in lane if row["frame"] == score_origin["frame"]), None)
    plane_ms = station_crossing_ms(lane, 0 if direction == "out" else 4800, direction == "out")
    deadline = None
    if control_ms is not None and anchor and plane_ms is not None:
        deadline = score_origin["seconds"] + (plane_ms - anchor["elapsed_ms"] + control_ms) / 1000
    leg["readiness"] = readiness(events, deadline, direction)
    # A late midpoint counts even when the last gate clears before the final deadline.
    control_midpoint_ms = control.get("return_midpoint_ms" if inbound_control else "control_midpoint_ms")
    if deadline is not None and control_midpoint_ms is not None and "midOpen" in events:
        middle_deadline = deadline - (control_ms - control_midpoint_ms) / 1000
        middle_delta = (events["midOpen"]["seconds"] - middle_deadline) * 1000
        leg["readiness"]["mid_open_minus_deadline_ms"] = middle_delta
        if middle_delta > 0:
            leg["readiness"]["result"] = "miss"
    for marker, plane in (("midOpen", 2400), ("clear", 4800 if direction == "out" else 0)):
        # Count stationary samples against a blocking plane. A bend or shorter
        # path can also change the elapsed time without any gate contact.
        if marker not in events:
            continue
        limit = events[marker]["frame"]
        leg[marker + "_stationary_ms"] = sum(
            after["interval_ms"] for before, after in zip(lane, lane[1:])
            if after["frame"] <= limit and abs(plane - after["station_cm"]) < 90
            and abs(after["station_cm"] - before["station_cm"]) < .01
        )
    leg["readiness"]["control_lane_ms"] = control_ms
    leg["readiness"]["inbound_symmetric_proxy"] = direction == "in" and not inbound_control and control_ms is not None
    if leg["measured_lane_ms"] is not None and control_ms is not None:
        leg["lane_over_control_ms"] = leg["measured_lane_ms"] - control_ms
    increasing = direction == "out"
    mid_plane_ms = station_crossing_ms(lane, 2400, increasing)
    near_plane_ms = station_crossing_ms(lane, 0 if increasing else 4800, increasing)
    if mid_plane_ms is not None and near_plane_ms is not None and mid_plane_ms >= near_plane_ms:
        midpoint_ms = mid_plane_ms - near_plane_ms
        leg["near_to_mid_plane_ms"] = midpoint_ms
        if control_midpoint_ms is not None:
            leg["midpoint_over_control_ms"] = midpoint_ms - control_midpoint_ms


def readiness(events, deadline, direction):
    ready = events.get("ready")
    clear = events.get("clear")
    mid_open = events.get("midOpen")
    arrival = max(ready["seconds"], clear["seconds"], mid_open["seconds"]) if ready and clear and mid_open else None
    delta = (arrival - deadline) * 1000 if arrival is not None and deadline is not None else None
    return {
        "result": "unscored" if deadline is None else "hit" if delta is not None and delta <= 0 else "miss",
        "usable_minus_deadline_ms": delta,
        "ready_minus_deadline_ms": (ready["seconds"] - deadline) * 1000 if ready and deadline is not None else None,
        "clear_minus_deadline_ms": (clear["seconds"] - deadline) * 1000 if clear and deadline is not None else None,
        "origin": "cross" if direction == "out" else "lane",
    }


def load_capture(folder):
    launch = json.loads((folder / "Launch.json").read_text(encoding="utf-8-sig"))
    command = json.dumps(launch)
    log = (folder / "Walk.log").read_text(encoding="utf-8-sig", errors="replace")
    with (folder / "Frames.csv").open(newline="", encoding="utf-8-sig") as stream:
        frames = list(read_frames(stream))
    if not frames:
        raise ValueError("Frames.csv has no samples")
    flags = set(re.findall(r"(?<![\w-])-(Passage61\w+)\b", command + "\n" + log, re.I))
    flags = {flag.lower() for flag in flags}
    control = "passage61control" in flags
    fast = "passage61fast" in flags
    movement = "dash" if fast else "walk"
    outcome = re.findall(r"PASSAGE60 RESULT (PASS|FAIL) ([^\r\n]+)", log)
    status, reason = outcome[-1] if outcome else ("missing", "")
    return {
        "label": folder.name, "launch": launch, "movement": movement,
        "control": control, "status": status, "reason": reason,
        "fault_or_reverse": bool(flags & {"passage61reject", "passage61delay", "passage61reverse"}),
        "dash_observed": sorted({leg.removesuffix("bound") for leg in re.findall(r"PASSAGE61 dash leg=(\w+)", log)}),
        "legs": parse_trace(log), "frames": frames,
    }


def verify_matrix(root, prefix, captures, interrupted):
    """Reject missing pairs or a mismatched measurement before reporting a fraction."""
    expected = {prefix + mode for mode in ("Walk", "Dash")}
    expected.update(f"{prefix}{part}{index:02}" for index in range(1, 26) for part in "NR")
    if (set(captures) | interrupted) != expected or interrupted & set(captures):
        raise ValueError(f"Incorrect matrix labels: {sorted(set(captures) ^ expected)}")
    for label in interrupted:
        log = (root / label / "Walk.log").read_text(encoding="utf-8-sig", errors="replace")
        if "GPU crash detected" not in log or "PASSAGE60 RESULT PASS" in log:
            raise ValueError(f"{label} lacks the declared GPU crash evidence")
    if len({c["launch"]["ModuleHash"] for c in captures.values()}) != 1:
        raise ValueError("Mixed packaged modules")
    cases = set()
    for label, sample in captures.items():
        flags = sample["launch"]["Arguments"]
        if sample["status"] != "PASS" or sample["fault_or_reverse"]:
            raise ValueError(f"{label} is not a successful ordinary sample")
        if not {"-ResX=2560", "-ResY=1440", "-Passage61Measure", "-d3d12", "-NoVSync"} <= set(flags):
            raise ValueError(f"{label} does not match the capture protocol")
        if sample["control"]:
            if not sample.get("control_ms") or not sample.get("return_ms"):
                raise ValueError(f"{label} lacks a control direction")
            continue
        cases.add(next(arg for arg in flags if arg.startswith("-Passage60Case=")))
        first = label.startswith(prefix + "N")
        expected_types = ["new", "deposit"] if first else ["resume", "final"]
        legs = sample["legs"]
        if [leg["type"] for leg in legs] != expected_types or legs[0]["id"] != legs[1]["id"]:
            raise ValueError(f"{label} has an unexpected visit pair")
        for leg in legs:
            if leg["missing_events"] or leg["readiness"]["result"] == "unscored" or leg["measured_lane_ms"] is None:
                raise ValueError(f"{label} lacks comparable events {leg['missing_events']}")
            if leg["readiness"]["inbound_symmetric_proxy"]:
                raise ValueError(f"{label} lacks a reverse control")
        if not first:
            source = prefix + "N" + label[-2:]
            def banks(name, stage):
                path = root / name / f"Banks{stage}.json"
                return [(item["Path"], item["SHA256"]) for item in json.loads(path.read_text(encoding="utf-8-sig"))]
            before = banks(label, "Before")
            if not before or before != banks(source, "After") or legs[0]["run"] != captures[source]["legs"][0]["run"]:
                raise ValueError(f"{label} did not resume the recorded banks")
    if len(cases) != 9:
        raise ValueError("Missing mission modes")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("labels", nargs="*", help="Capture directory labels (default: all)")
    parser.add_argument("--root", type=Path,
                        default=Path(__file__).resolve().parents[1] / "Saved" / "Step61Evidence")
    parser.add_argument("--match", action="append", default=[], metavar="RUN=CONTROL",
                        help="Override automatic selection of a unique same-movement control")
    parser.add_argument("--gpu-crash", action="append", default=[], metavar="LABEL",
                        help="Count a documented GPU interruption separately, never as a pass")
    parser.add_argument("--matrix", help="Select and validate the 100-traversal roster by prefix")
    parser.add_argument("--json", type=Path, help="Write full JSON to this path")
    args = parser.parse_args()
    try:
        matches = dict(item.split("=", 1) for item in args.match)
        labels = args.labels or sorted(path.name for path in args.root.iterdir() if (path / "Frames.csv").is_file())
        if args.matrix:
            labels = [label for label in labels if label.startswith(args.matrix)]
        captures = {label: load_capture(args.root / label)
                    for label in dict.fromkeys([*labels, *matches.values()])}
    except (OSError, KeyError, ValueError) as error:
        parser.error(str(error))
    if not captures or matches.keys() - captures.keys():
        parser.error("Provide capture labels and valid RUN=CONTROL pairs")

    controls = defaultdict(list)
    for capture in captures.values():
        if not capture["control"]:
            continue
        duration = travel_ms(capture["frames"], "out")
        valid = capture["status"] == "PASS" and "clear control lane crossed far plane" in capture["reason"]
        if capture["movement"] == "dash" and "out" not in capture["dash_observed"]:
            valid = False
        capture["control_ms"] = duration if valid else None
        capture["return_ms"] = travel_ms(capture["frames"], "in") if valid else None
        if capture["return_ms"] is not None:
            midpoint = station_crossing_ms(capture["frames"], 2400, False)
            start = station_crossing_ms(capture["frames"], 4800, False)
            capture["return_midpoint_ms"] = midpoint - start if midpoint is not None else None
        capture["control_midpoint_ms"] = outbound_midpoint_ms(capture["frames"]) if valid else None
        if capture["control_ms"] is not None:
            controls[capture["movement"]].append(capture["label"])

    groups = defaultdict(lambda: {"hit": 0, "miss": 0, "unscored": 0})
    print("Capture | Movement | Type | Probe | Readiness | Lane ms | Control ms | p99 ms | 1% low FPS | >33 ms | >50 ms")
    for label, capture in captures.items():
        rows = capture.pop("frames")
        capture["capture_stats"] = frame_stats(rows)
        if capture["control"]:
            capture["legs"] = []
            print(f"{label} | {capture['movement']} | control | {capture['status']} | - | {display(capture['control_ms'])}")
            continue
        movement = capture["movement"]
        candidates = controls[movement]
        matched = matches.get(label, candidates[0] if len(candidates) == 1 else None)
        capture["matched_control"] = matched
        control = captures[matched] if matched in candidates else {}
        if not capture["legs"]:
            print(f"{label} | {movement} | missing trace | unscored ({capture['status']})")
        for leg in capture["legs"]:
            direction = leg["direction"]
            usable_control = control
            if capture["status"] != "PASS" or capture["fault_or_reverse"] or (movement == "dash" and direction not in capture["dash_observed"]):
                usable_control = {}
            summarize_leg(leg, rows, usable_control)
            result = leg["readiness"]["result"]
            leg_type = leg.get("type", direction)
            if not capture["fault_or_reverse"]:
                groups[f"{leg_type}/{movement}"][result] += 1
            timing = leg["whole"].get("interval_ms") or {}
            print(" | ".join(map(display, [
                label, movement, leg_type, capture["status"], result,
                leg["measured_lane_ms"], leg["readiness"]["control_lane_ms"],
                timing.get("p99_ms"), timing.get("low_1pct_fps"),
                timing.get("over_33_ms"), timing.get("over_50_ms"),
            ])))

    if args.matrix:
        verify_matrix(args.root, args.matrix, captures, set(args.gpu_crash))
        print(f"Recorded legs {sum(len(c['legs']) for c in captures.values())}/100")
        for label in args.gpu_crash:
            print(f"{label} | GPU crash | interrupted visit and missing return | 2 unscored")
    print("\nGroup | Hits | Misses | Unscored")
    for key, counts in sorted(groups.items()):
        print(f"{key} | {counts['hit']} | {counts['miss']} | {counts['unscored']}")
    if args.json:
        report = {"captures": captures, "readiness_by_type_and_movement": groups,
                  "gpu_interruptions": args.gpu_crash, "notes": [
            "Inbound uses the reverse control leg when recorded. Older outbound-only controls are marked as symmetric proxies.",
            "Deadlines start at the interpolated threshold plane. Earlier outbound prefetch and inbound swap are shown separately.",
            "Inclusive sections may share frames. Signed intervals expose marker order and can be negative.",
            "Choose --match when controls differ in run conditions. Automatic matching checks movement only.",
            "Actor and memory peaks describe sampled values. Thread and GPU timings are the latest published counters.",
            "Missing bracketing samples leave the observed lane time unavailable.",
        ]}
        args.json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")


def display(value):
    if value is None:
        return "-"
    return f"{value:.2f}" if isinstance(value, float) else str(value)


if __name__ == "__main__":
    main()
