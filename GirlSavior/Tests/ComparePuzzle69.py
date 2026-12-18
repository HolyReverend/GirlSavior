"""Compare Editor TableReturnRooms sweeps for the same seven cards and two resource replays."""
import argparse
from collections import Counter, defaultdict
import csv
import json
from pathlib import Path


def read(log):
    routes = {}
    prefix = "LogTemp: Display: PuzzlePlacement,"
    with log.open(encoding="utf-8-sig", errors="replace") as stream:
        for line in stream:
            if prefix not in line:
                continue
            profile, level, seed, size, alternate, spurs, combat, gates, ends, traps, *reserve = line.partition(prefix)[2].strip().split(",")
            key = profile, int(level), int(seed)
            assert key not in routes, key
            routes[key] = (int(size), int(alternate), int(spurs), int(combat), gates, ends, traps, int(reserve[0]) if reserve else None)
    profiles = {key[0] for key in routes}
    assert len(profiles) == 9
    assert set(routes) == {(m, level, seed) for m in profiles for level in range(1, 11) for seed in range(64)}
    return routes


def summarize(routes, check):
    totals = defaultdict(Counter)
    for (profile, level, seed), (size, alternate, spurs, combat, gates, ends, traps, reserve) in routes.items():
        families = [family for token, family in (("ThreeChests", "chests"), ("MagicMirrors", "mirrors"),
                    ("MagicShootingGallery", "gallery"), ("Compact.", "plates")) if token in ends]
        count = gates.count("|")
        if check:
            assert count == int(size >= 30) and ends.count("|") == spurs and families, (profile, level, seed)
            assert reserve in (0, 1)
        for group in (profile, "total"):
            row = totals[group]
            row.update(families)
            row.update(routes=1, mandatory_size=int(size >= 30), gates=count, door=int("CapriciousDoor" in gates),
                       key=int("RunawayKey" in gates), spurs=spurs, four_spurs=int(spurs == 4), combat=combat,
                       traps=traps.count("|"), split=int(alternate > 0), combined=int(count and "plates" in families))
            if reserve is not None:
                row.update(reserve=reserve)
            if len(families) == 1:
                row.update(["sole_" + families[0]])
            if "plates" in families and gates:
                row.update(["key_plates" if "RunawayKey" in gates else "door_plates"])
    if check:
        for row in totals.values():
            assert all(row[field] for field in ("sole_chests", "sole_mirrors", "sole_plates", "sole_gallery", "door_plates", "key_plates"))
    return totals


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("current", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    old, new = read(args.baseline), read(args.current)
    assert old.keys() == new.keys()
    assert all(old[k][0] == new[k][0] and old[k][2] == new[k][2] for k in old)
    result = {"before": summarize(old, False), "after": summarize(new, True)}
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "Comparison.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
    with (args.output / "Routes.csv").open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream)
        writer.writerow("profile level seed size alternate spurs combat gates terminals traps reserve".split())
        for key in sorted(new):
            writer.writerow([*key, *new[key]])
    for revision, counts in result.items():
        print(revision, dict(counts["total"]))
