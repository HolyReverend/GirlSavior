"""Check one walk log independently of the in-process probe and save compact metrics."""
import json
import math
from pathlib import Path
import re
import sys


def check(label):
    root = Path(__file__).resolve().parents[1] / "Saved" / "Step56Evidence" / label
    log = (root / "Walk.log").read_text(encoding="utf-8", errors="replace")
    launch = json.loads((root / "Launch.json").read_text(encoding="utf-8-sig"))
    prepared = "-Passage56Prepared" in launch["Arguments"]
    trips = 1 if prepared else 3
    assert log.count("PASSAGE56 RESULT PASS") == 1 and "PASSAGE56 RESULT FAIL" not in log
    assert "Pause and held input verified" in log
    assert not re.search(r"Fatal error|Ensure condition failed|Log(?:Seamless|Passage56): Error:", log)
    sessions = re.findall(r"Outbound (\d+) transition=(\w+) run=(\w+) generation=(\d+)", log)
    assert len(sessions) == trips and len(set(row[1] for row in sessions)) == trips
    assert len(set(row[2] for row in sessions)) == trips
    assert all((int(row[3]) > 0) == prepared for row in sessions)
    assert log.count("Mock arrival at") == 1 and log.count("Isolated return at") == 1
    # An aborted visit queues the destination unload on the crossing frame.
    # Require the next Camp sample to have released it, and one stream on the full return.
    crossings = list(re.finditer(r"Returned (\d+) at -[\d.]+ streams=(\d+)", log))
    assert len(crossings) == trips
    for number, crossing in enumerate(crossings, 1):
        assert int(crossing[1]) == number
        assert int(crossing[2]) in ((1, 2) if number < trips else (1,))
        sample = re.search(r"Sample world=.*", log[crossing.end():])
        assert sample and f"camp=1 mock=0 requests={number} returns={number}" in sample[0]
    assert log.count("Cancelled outward request") == trips - 1
    registrations = re.findall(r"Camp registered level=(\S+) door=ResourceGathering.Weapon", log)
    assert len(registrations) == len(set(registrations)) == (2 if prepared else 3)
    gates = {name: False for name in ("Entry", "Midpoint", "Rear", "Front")}
    closed = []
    for key, state, gap in re.findall(r"gate=(\w+) open=(\d) clearance=([\d.-]+)", log):
        assert gates[key] != bool(int(state))
        gates[key] = bool(int(state))
        if not gates[key]:
            closed.append(float(gap))
        assert not (gates["Rear"] and gates["Front"])
    assert min(closed) > 32 and not any(gates.values())
    samples = re.findall(r"Sample (world=\d+ player=\d+ pawn=\d+ camera=\d+) cameraPos=V\((.*?)\) leg=\d+ pos=V\((.*?)\)", log)
    identities = set(s[0] for s in samples)
    assert len(samples) > 80 and len(identities) == 1

    def vector(source):
        axes = dict(re.findall(r"([XYZ])=([-\d.]+)", source))
        return [float(axes.get(axis, 0)) for axis in "XYZ"]

    offsets = [[a - b for a, b in zip(vector(camera), vector(pawn))] for _, camera, pawn in samples]
    drift = max(math.dist(offsets[0], offset) for offset in offsets)
    assert drift < 230, drift
    result = dict(label=label, module=launch["ModuleHash"], identity=identities.pop(), samples=len(samples),
                  cameraOffsetExcursionCm=round(drift, 2), minClosingClearanceCm=min(closed),
                  mounts=len(registrations), requests=trips, generation=int(sessions[0][-1]))
    (root / "Checks.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
    print(result)


if __name__ == "__main__":
    for name in sys.argv[1:]:
        check(name)
