"""Validate a completed Step 62 single-process run and export settled samples."""
import argparse
import collections
import csv
from pathlib import Path
import re


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def parse_fields(line):
    return dict(re.findall(r"(\w+)=(-?\d+(?:\.\d+)?)(?= |$)", line))


def inspect(log):
    lines = log.splitlines()
    require(log.count("PASSAGE62 SOAK PASS cycles=100 returns=127") == 1, "incomplete single-process run")
    require("PASSAGE60 RESULT PASS" in log and "PASSAGE60 RESULT FAIL" not in log, "failed run")
    settled = [parse_fields(line) for line in lines if "PASSAGE62 settled " in line]
    require([int(s["leg"]) for s in settled] == list(range(-2, 125)), "missing or repeated return")
    require(log.count("event=withdraw ") == 25, "missing reversal")
    require(log.count("terminal success run=") == 25, "wrong final delivery count")
    visits = re.findall(r"admitted campaign=(\w+) mission=([^ ]+) door=([^ ]+) run=(\w+) visit=(\d+)", log)
    require(len(visits) == 102 and len({v[0] for v in visits}) == 1, "admission or campaign drift")
    gathering = collections.defaultdict(list)
    mixed = collections.defaultdict(list)
    for _, mission, door, run, visit in visits:
        require(mission == door, "wrong doorway")
        bucket = gathering if mission == "ResourceGathering.Weapon" else mixed
        bucket[run].append(int(visit))
    require(len(gathering) == 25 and all(v == [1, 2, 3] for v in gathering.values()), "gathering series drift")
    require(len(mixed) == 2 and all(v == list(range(1, len(v) + 1)) for v in mixed.values()), "mixed series drift")
    require(log.count("PASSAGE62 topology ") == len(visits), "unverified topology")
    for row in settled[1:]:
        require(all(row[key] == settled[1][key] for key in
                    ("actors", "persistent", "handles", "levels", "entrances", "interactions", "callbacks", "mappings")),
                f"retained state changed at leg {row['leg']}")
        require(float(row["drift"]) < .1 and row["handles"] == "1", "anchor or handle drift")
    inventory = [parse_fields(line) for line in lines if "PASSAGE62 inventory " in line and "gc=after " in line]
    require([int(row["completed"]) for row in inventory] == list(range(0, 101, 10)), "missing post-GC sample")
    timers = re.findall(r"(\d+) Active Timers", log)
    require(len(timers) == 11 and len(set(timers)) == 1, "timer count drift")
    for row, count in zip(inventory, timers):
        row["timers"] = count
    print("100 cycles, 127 returns, 25 reversals, 102 admissions, 25 terminal deliveries, 2 retained runs")
    print("Post-GC ranges", {key: (min(int(row[key]) for row in inventory), max(int(row[key]) for row in inventory))
                             for key in inventory[0] if key != "completed"})
    return inventory


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--csv", type=Path)
    args = parser.parse_args()
    samples = inspect(args.log.read_text(encoding="utf-8-sig", errors="replace"))
    if args.csv:
        with args.csv.open("x", encoding="utf-8", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=samples[0])
            writer.writeheader()
            writer.writerows(samples)
