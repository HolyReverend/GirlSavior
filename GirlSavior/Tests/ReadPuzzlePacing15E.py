"""Extract in-game timing and combat counters from rendered 15E probe runs."""

import argparse
import json
from pathlib import Path
import re


PAIR = re.compile(r"(\w+)=([^\s]+)")


def fields(line):
    result = {}
    for key, value in PAIR.findall(line):
        if re.fullmatch(r"-?\d+", value) and key != "run":
            result[key] = int(value)
        elif re.fullmatch(r"-?\d+\.\d+", value):
            result[key] = float(value)
        else:
            result[key] = value
    return result


def read_case(path):
    phases = {}
    puzzle_check = None
    puzzle_outcome = None
    expedition_outcome = None
    extraction = None
    settlement = None
    pressure_source = None
    materials = {}
    for line in path.read_text(encoding="utf-8-sig", errors="replace").splitlines():
        if "15E PUZZLE phase=" in line:
            event = fields(line.split("15E PUZZLE ", 1)[1])
            event["phase"] = event["phase"].lower()
            assert event["phase"] not in phases, (path, event)
            phases[event["phase"]] = event
        elif "15E PUZZLE CHECK PASS " in line:
            puzzle_check = fields(line.split("15E PUZZLE CHECK PASS ", 1)[1])
        elif "15E LIVE PUZZLE RESULT " in line:
            marker = line.split("15E LIVE PUZZLE RESULT ", 1)[1]
            puzzle_outcome = {"passed": marker.startswith("PASS "), **fields(marker)}
        elif "15E EXPEDITION RESULT " in line:
            marker = line.split("15E EXPEDITION RESULT ", 1)[1]
            expedition_outcome = {"passed": marker.startswith("PASS "), **fields(marker)}
        elif "14D GENERATED extraction " in line:
            extraction = fields(line.split("14D GENERATED extraction ", 1)[1])
        elif "15E PUZZLE settled " in line:
            settlement = fields(line.split("15E PUZZLE settled ", 1)[1])
        elif "15E PUZZLE settled_material " in line:
            award = fields(line.split("15E PUZZLE settled_material ", 1)[1])
            materials[award["material"]] = award["count"]
        elif "15E PUZZLE pressure_source=" in line:
            pressure_source = fields(line.split("15E PUZZLE ", 1)[1])

    def interval(first, last):
        if first not in phases or last not in phases:
            return None
        seconds = phases[last]["t"] - phases[first]["t"]
        assert seconds >= 0.0, (path, first, last)
        return round(seconds, 3)

    assert phases and expedition_outcome, path
    runs = {phase["run"] for phase in phases.values()}
    assert runs == {expedition_outcome["run"]}, path
    assert not settlement or sum(materials.values()) == settlement["materials"], path
    first_action = "request" if "request" in phases else "show"
    durations = {
        "approach_to_puzzle": interval("run_start", "enter"),
        "entered_to_first_action": interval("enter", first_action),
        "first_action_to_solve": interval(first_action, "solve"),
        "entered_to_solve": interval("enter", "solve"),
        "pressure_to_clear": interval("pressure_enter", "pressure_clear"),
        "solve_to_collect": interval("solve", "claim"),
        "charge_to_verified_rescue": interval("charge", "rescue_verified"),
        "active_route_to_extraction": interval("run_start", "extract"),
    }
    return dict(log=str(path), phases=phases, seconds=durations, pressure=pressure_source,
                puzzle_check=puzzle_check, puzzle_result=puzzle_outcome, expedition=expedition_outcome,
                extraction=extraction, settlement=settlement, materials=materials)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("logs", nargs="+", type=Path)
    args = parser.parse_args()
    record = [read_case(path) for path in args.logs]
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
