"""Read Step 37 development layout exports and paired Step 36 evidence.

The cases JSON is an array. Paths are relative to that file. Each case has an
id and layoutExport. Set card to look up an exact seed/shape in BeforeIndex.
Supplemental controls may use baselineControl (same structure as index controls).
The export supplies ordered routes through its links and named exit sources.

Optional case fields:
  earlyExitRoomId / finalExitRoomId: use only if an exit has no source record.
  optionalCombatRooms: finite rooms which the route permits the player to bypass.
  candidateChallenges / baselineChallenges: rows with roomId, sourceId,
    kind ("puzzle", "trap", "package"), optional (bool), and tier (1..3)
    or points (package only, omit for a symbolic fixed cost). Candidate puzzle
    assignments are read directly from the export and need no metadata row.
  challengeEvidence: evidence that both challenge lists cover their respective
    layouts, including protected authored parts absent from the export.
  baselineOrdinaryRooms: exhaustive ordinary wave source placement IDs from the
    baseline; authoring evidence for classifications goes in challengeEvidence.
  baselineOptionalCombatRooms: subset of baselineOrdinaryRooms that is bypassable.
  contexts: baseline and candidate, each with typeSnapshot (object or serialized
    JSON), rawProgress, objectiveId, loadout, gates, torch, and evidence.
    Candidate snapshot, progress and objective ID come from the export.
  runs: rows with orderedPath, settlement ("early" or "final"), observations
    (BeforeIndex observation case names in temporal order), settlementEvidence,
    policy (clear, bypass, wait strings), samePolicyEvidence and complete whole
    telemetry (complete: true). walkedRooms lists the actual ordered trace
    including returns. It must start at entry and visit the ordered path without
    crossing to another branch or pocket. Exits and optional detours use separate
    runs. A zero at an ordinary source requires explicit zeroCommitRooms.
"""

import argparse
from collections import defaultdict
import json
import math
from pathlib import Path
import re


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def integer(value, minimum=0):
    return type(value) is int and value >= minimum


def all_paths(links, entry, exit_room):
    adjacent = defaultdict(set)
    for _, first, _, second, _, _ in links:
        adjacent[first].add(second)
        adjacent[second].add(first)

    def walk(path):
        if path[-1] == exit_room:
            yield path
            return
        for neighbor in sorted(adjacent[path[-1]] - set(path)):
            yield from walk(path + [neighbor])

    return list(walk([entry]))


def exit_room(export, case, kind, rooms):
    recorded = {source["roomId"] for source in export["sources"] if source["kind"] == kind}
    room_id = case.get(f"{kind[0].lower()}{kind[1:]}RoomId")
    if len(recorded) == 1:
        expected = next(iter(recorded))
        if room_id and room_id != expected:
            raise ValueError(f"{kind} metadata disagrees with export")
        room_id = expected
    if len(recorded) > 1 or room_id not in rooms:
        raise ValueError(f"Missing or ambiguous {kind} placement")
    return room_id


def export_links(layout):
    return [
        [link["connectionId"], link["first"]["roomInstanceId"], link["first"]["openingId"],
         link["second"]["roomInstanceId"], link["second"]["openingId"], link["insertKind"]]
        for link in layout["connections"]
    ]


def accessible_pocket_rooms(links, path, outside_paths):
    remaining = set(outside_paths)
    connected = set(path)
    while True:
        attached = {room for _, first, _, second, _, _ in links
                    for anchor, room in ((first, second), (second, first))
                    if anchor in connected and room in remaining}
        if not attached:
            return sorted(connected - set(path))
        connected.update(attached)
        remaining.difference_update(attached)


def baseline_link(row):
    *endpoints, insert = row
    if isinstance(insert, str):
        match = re.fullmatch(r"<GirlSaviorRoomInsert\.\w+: (\d+)>", insert)
        insert = int(match[1]) if match else insert
    return [*endpoints, insert]


def comparable_context_reasons(case, control, export, rooms, links, paths, early):
    if control is None:
        return ["No exact baseline control for card, seed and shape"]
    reasons = []
    layout = export["layout"]
    request = layout["request"]
    if control["mission"] != request["missionId"]:
        reasons.append("Mission differs")
    if control["map"].split(".")[0] != export["destination"].split(".")[0]:
        reasons.append("Destination map differs")
    if set(control["union"]) != set(rooms) or set(map(tuple, control["paths"])) != set(map(tuple, paths)):
        reasons.append("Full paths or the set of distinct placements differs")
    if control["earlyPrefix"] != early:
        reasons.append("Early-exit prefix differs")
    if sorted(map(baseline_link, control["links"])) != sorted(links):
        reasons.append("Connection IDs, endpoints or inserts differ")
    for room_id, room in rooms.items():
        old_room = control["rooms"].get(room_id)
        if not old_room:
            reasons.append(f"Baseline geometry missing for {room_id}")
            continue
        center = [room["gridX"] * layout["gridStepCm"], room["gridY"] * layout["gridStepCm"], 0]
        if (len(old_room["center"]) != 3
                or not all(math.isclose(old, new, abs_tol=0.1) for old, new in zip(old_room["center"], center))
                or not math.isclose((old_room["yaw"] - 90 * room["yawQuarterTurns"] + 180) % 360 - 180,
                                    0, abs_tol=0.1)
                or old_room["template"] != room["templateId"]):
            reasons.append(f"Placement geometry differs for {room_id}")
        old_role = control.get("roles", {}).get(room_id)
        if old_role is not None and old_role != room["roleId"]:
            reasons.append(f"Placement role differs for {room_id}")

    contexts = case.get("contexts", {})
    old_context = contexts.get("baseline", {})
    new_context = dict(contexts.get("candidate", {}),
                       typeSnapshot=request["budget"].get("typeSnapshot"),
                       rawProgress=request["budget"].get("rawProgress"), objectiveId=request.get("objectiveId"))
    if not old_context.get("evidence") or not new_context.get("evidence"):
        reasons.append("Missing evidence for matching launch states")
    for key in ("typeSnapshot", "rawProgress", "objectiveId", "loadout", "gates", "torch"):
        old_value, new_value = old_context.get(key), new_context.get(key)
        if key == "typeSnapshot":
            old_value, new_value = [json.loads(value) if isinstance(value, str) else value
                                    for value in (old_value, new_value)]
        if old_value is None or new_value is None:
            reasons.append(f"Missing paired {key}")
        elif old_value != new_value or (key in ("gates", "torch") and old_value != control.get(key)):
            reasons.append(f"Paired {key} differs")
    return reasons


def challenge_rows(rows, rooms):
    result = []
    seen = set()
    for row in rows:
        room, source, kind = (row[key] for key in ("roomId", "sourceId", "kind"))
        optional = row["optional"]
        identity = (None if kind == "package" else room, source)
        if room not in rooms or not source or identity in seen or type(optional) is not bool:
            raise ValueError(f"Unknown room, duplicate source or invalid optional flag in {row}")
        seen.add(identity)
        if kind in ("puzzle", "trap") and integer(row.get("tier"), 1) and row["tier"] <= 3:
            points = row["tier"] + (kind == "puzzle")
        elif kind == "package" and (row.get("points") is None or integer(row["points"])):
            points = row.get("points")
        else:
            raise ValueError(f"Invalid challenge score in {row}")
        result.append(dict(roomId=room, sourceId=source, kind=kind, optional=optional, points=points))
    return result


def workload(placements, rows, valid_rooms, covered, whole_layout=False):
    ordered_rooms = list(dict.fromkeys(placements))
    included = [row for row in rows if row["roomId"] in ordered_rooms]
    required = sum(row["points"] or 0 for row in included if not row["optional"])
    optional = sum(row["points"] or 0 for row in included if row["optional"])
    unknown = [row for row in included if row["points"] is None]
    all_known = covered and set(ordered_rooms) <= valid_rooms
    return {
        "placements": ordered_rooms, "sources": included, "knownRequiredPoints": required,
        "knownOptionalPoints": optional, "symbolicPackages": unknown,
        "requiredPoints": required if all_known and not any(not row["optional"] for row in unknown) else None,
        "optionalPoints": optional if all_known and not any(row["optional"] for row in unknown) else None,
        **({"totalPoints": required + optional if all_known and not unknown else None} if whole_layout else {}),
    }


def normalized_run(value):
    return (value or "").replace("-", "").upper()


def observed_groups(run, path, observations, control, baseline_ordinary):
    reasons = []
    cases = run.get("observations", [])
    trace = run.get("walkedRooms", [])
    if not run.get("complete") or not run.get("settlementEvidence") or not cases:
        reasons.append("Missing full-interval telemetry or settlement evidence")
    if list(dict.fromkeys(trace)) != path or not trace or trace[-1] != path[-1]:
        reasons.append("Recorded traversal is incomplete or crosses branches")
    if not run.get("samePolicyEvidence") or not all(run.get("policy", {}).get(key)
                                                    for key in ("clear", "bypass", "wait")):
        reasons.append("Missing evidence for matched clear, bypass and wait policy")
    if len(cases) != len(set(cases)):
        reasons.append("An observation segment was listed more than once")
    events = defaultdict(list)
    seen_groups = set()
    logs = []
    expected_run = normalized_run(control["run"])
    for name in cases:
        observation = observations.get(name)
        if observation is None:
            reasons.append(f"Unknown baseline observation {name}")
            continue
        logs.append(observation["log"])
        entries = observation["roomEntries"]
        commits = observation["committedGroups"]
        if not any(normalized_run(row.get("knownRun")) == expected_run
                   for row in entries + commits + observation.get("markers", [])):
            reasons.append(f"Observation {name} has no evidence of the matching baseline run")
        for entry in entries:
            if normalized_run(entry.get("knownRun")) == expected_run and entry["room"] not in path:
                reasons.append(f"Observation {name} enters an off-path room {entry['room']}")
        for event in sorted(commits, key=lambda row: row["line"]):
            room = event["room"]
            if normalized_run(event.get("knownRun")) != expected_run:
                reasons.append(f"Unattributed group in {name} at line {event['line']}")
                continue
            if room not in path or not integer(event["members"], 1):
                reasons.append(f"Invalid or off-path commit in {name} at line {event['line']}")
                continue
            if room not in baseline_ordinary:
                continue
            group_key = (room, event["group"])
            if group_key in seen_groups:
                reasons.append(f"Duplicate committed group {event['group']} in {room}")
                continue
            seen_groups.add(group_key)
            events[room].append(event)

    explicit_zeros = set(run.get("zeroCommitRooms", []))
    if explicit_zeros - (set(path) & baseline_ordinary) or explicit_zeros & events.keys():
        reasons.append("Explicit zero conflicts with the route, an ordinary placement or a commit")
    totals = {}
    for room in path:
        if room not in baseline_ordinary:
            continue
        commits = events[room]
        if not commits and room not in explicit_zeros:
            reasons.append(f"No commit or witnessed zero at ordinary source {room}")
        totals[room] = dict(oldWaveProfile=control["rooms"][room].get("waveProfile"),
                            firstSuccessfulGroupSize=commits[0]["members"] if commits else None,
                            observedCommittedMembers=sum(row["members"] for row in commits)
                            if commits or room in explicit_zeros else None,
                            commits=commits)
    return totals, list(dict.fromkeys(reasons)), logs


def required_packages(summary):
    return {(row["roomId"], row["sourceId"], row["points"])
            for row in summary["sources"] if row["kind"] == "package" and not row["optional"]}


def compare_path(path, settlement, summary, case, control, observations, old_rows, old_ordinary, reasons):
    result = dict(exit=settlement, candidate=summary, baselineRuns=[], comparisonReasons=reasons.copy())
    matching = [run for run in case.get("runs", [])
                if run.get("orderedPath") == path and run.get("settlement") == settlement]
    if not matching or control is None:
        result["comparisonReasons"].append("No complete baseline run assigned to this exact exit and path")
        return result
    for run in matching:
        totals, run_reasons, logs = observed_groups(run, path, observations, control, old_ordinary)
        old_optional = set(case.get("baselineOptionalCombatRooms", []))
        ordinary_rows = [dict(roomId=room, kind="ordinaryCombat", sourceId="oldObservedGroups",
                              points=total["observedCommittedMembers"], optional=room in old_optional)
                         for room, total in totals.items() if total["observedCommittedMembers"] is not None]
        old = workload(path, old_rows + ordinary_rows, set(control["rooms"]), not reasons and not run_reasons)
        comparison_reasons = reasons + run_reasons
        if required_packages(old) != required_packages(summary):
            comparison_reasons.append("Fixed authored packages differ or lack a shared identity and cost")
        delta = None if comparison_reasons else summary["knownRequiredPoints"] - old["knownRequiredPoints"]
        has_ordinary_fight = any(row["kind"] == "ordinaryCombat" and not row["optional"]
                                 for row in summary["sources"] + old["sources"])
        growth = None if delta is None or settlement != "final" or not has_ordinary_fight else delta > 0
        result["baselineRuns"].append(dict(
            observations=run.get("observations", []), logs=logs, policy=run.get("policy"),
            settlementEvidence=run.get("settlementEvidence"), ordinaryRooms=totals, workload=old,
            comparisonReasons=comparison_reasons, comparable=not comparison_reasons,
            requiredDeltaPoints=delta, requiredGrowthPassed=growth,
        ))
    return result


def measure(case, export, before):
    result = dict(id=case["id"], layoutExport=case["layoutExport"], runId=export.get("runId"))
    if export.get("authoredFallback"):
        return dict(result, status="incomparable", reasons=["Candidate used authored fallback: "
                                                            + export.get("fallbackReason", "")])
    if export.get("schemaVersion") != 4:
        return dict(result, status="incomparable", reasons=["Candidate is missing a schema-4 export"])
    layout = export["layout"]
    rooms = {room["slotId"]: room for room in layout["rooms"]}
    if len(rooms) != len(layout["rooms"]):
        raise ValueError("Duplicate placement IDs in candidate layout")
    links = export_links(layout)
    if any(first not in rooms or second not in rooms for _, first, _, second, _, _ in links):
        raise ValueError("Connection references an unknown placement")
    entry = export["entryRoomId"]
    final = exit_room(export, case, "FinalExit", rooms)
    early_exit = exit_room(export, case, "EarlyExit", rooms)
    paths = all_paths(links, entry, final)
    prefixes = all_paths(links, entry, early_exit)
    if entry not in rooms or not paths or len(prefixes) != 1:
        raise ValueError("Expected connected full paths and a unique early-exit prefix")
    early = prefixes[0]
    outside_paths = set(rooms) - set().union(*map(set, paths), set(early))
    optional_combat = set(case.get("optionalCombatRooms", [])) | outside_paths
    if optional_combat - rooms.keys():
        raise ValueError("Unknown placement listed in optionalCombatRooms")
    candidate_challenges = list(case.get("candidateChallenges", []))
    if layout.get("puzzle"):
        puzzle = layout["puzzle"]
        if puzzle["role"] not in (1, 2):
            raise ValueError("Invalid candidate puzzle role")
        candidate_challenges.append(dict(
            roomId=puzzle["roomId"], sourceId=puzzle["puzzleId"], kind="puzzle",
            tier=puzzle["tier"], optional=puzzle["role"] == 2,
        ))
    rows = challenge_rows(candidate_challenges, rooms)
    for room_id, room in rooms.items():
        roles = room["finiteEncounterRoles"]
        if roles:
            rows.append(dict(roomId=room_id, sourceId="finiteRoster", kind="ordinaryCombat",
                             points=len(roles), optional=room_id in optional_combat))
    for row in rows:
        if row["roomId"] in outside_paths:
            row["optional"] = True
    controls = list(before["controls"])
    if case.get("baselineControl"):
        controls.append(case["baselineControl"])
    selected = [control for control in controls if control["card"] == case.get("card")
                and control["seed"] == layout["request"]["seed"] and control["shape"] == layout["shapeId"]]
    if len(selected) > 1:
        raise ValueError("Multiple baseline controls match the same card, seed and shape")
    control = selected[0] if selected else None
    reasons = comparable_context_reasons(case, control, export, rooms, links, paths, early)
    covered = bool(case.get("challengeEvidence"))
    if not covered:
        reasons.append("Missing exhaustive challenge and protected-package evidence")
    if "baselineOrdinaryRooms" not in case:
        reasons.append("Missing exhaustive baseline ordinary room classification")
    old_ordinary = set(case.get("baselineOrdinaryRooms", []))
    if set(case.get("baselineOptionalCombatRooms", [])) - old_ordinary:
        raise ValueError("baselineOptionalCombatRooms must be a subset of baselineOrdinaryRooms")
    old_rows = challenge_rows(case.get("baselineChallenges", []), control["rooms"] if control else rooms)
    if control and old_ordinary - control["rooms"].keys():
        raise ValueError("Unknown placement listed in baselineOrdinaryRooms")
    observations = {item["case"]: item for item in before["observations"]}
    result.update(status="planned", card=case.get("card"), seed=layout["request"]["seed"], shape=layout["shapeId"],
                  baselineRun=control["run"] if control else None, challengeEvidence=case.get("challengeEvidence"),
                  distinctUnion=workload(sorted(rooms), rows, set(rooms), covered, whole_layout=True),
                  outsideFullPaths=sorted(outside_paths))
    result["paths"] = []
    for path, settlement in [(early, "early")] + [(path, "final") for path in paths]:
        pocket = accessible_pocket_rooms(links, path, outside_paths)
        summary = workload(path + pocket, rows, set(rooms), covered)
        summary["placements"] = path
        summary["optionalPocketPlacements"] = pocket
        result["paths"].append(compare_path(path, settlement, summary, case, control, observations,
                                            old_rows, old_ordinary, reasons))
    return result


def required_ranges(results):
    points = defaultdict(list)
    for case in results:
        for path in case.get("paths", []):
            candidate = path["candidate"]["requiredPoints"]
            if candidate is not None:
                points[case.get("card"), path["exit"], "candidatePlanned"].append(candidate)
            for run in path["baselineRuns"]:
                old = run["workload"]["requiredPoints"]
                if run["comparable"] and old is not None:
                    points[case.get("card"), path["exit"], "baselineObserved"].append(old)
    ranges = {}
    for (card, exit_kind, category), scores in points.items():
        scope = ranges.setdefault(card or "Unspecified", {}).setdefault(exit_kind, {})
        scope[category] = dict(min=min(scores), max=max(scores), samples=len(scores))
    return ranges


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--before", type=Path, required=True)
    parser.add_argument("--cases", type=Path, required=True)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    before = read_json(args.before)
    results = []
    for case in read_json(args.cases):
        try:
            results.append(measure(case, read_json(args.cases.parent / case["layoutExport"]), before))
        except (KeyError, OSError, TypeError, ValueError) as error:
            results.append(dict(id=case.get("id"), status="invalidInput", reasons=[str(error)]))
    report = json.dumps(dict(baselinePackageSha256=before.get("baselinePackageSha256"),
                             cases=results, absoluteRequiredPointRanges=required_ranges(results)),
                        indent=2, ensure_ascii=False, sort_keys=True) + "\n"
    if args.output:
        args.output.write_text(report, encoding="utf-8")
    else:
        print(report, end="")
    return int(any(result["status"] == "invalidInput" for result in results))


if __name__ == "__main__":
    raise SystemExit(main())
