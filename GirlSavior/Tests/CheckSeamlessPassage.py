"""Validate captured movement and handoff evidence independently of the in-game verdict."""
import argparse
import json
from pathlib import Path
import re
import statistics
import struct

parser = argparse.ArgumentParser()
parser.add_argument("session", type=Path)
args = parser.parse_args()
log = (args.session / "Walk.log").read_text(encoding="utf-8-sig", errors="replace")
assert "PASSAGE54 RESULT PASS Returned to Camp attempt=10 recovered=4 stale=1 leg=9" in log
assert "RESULT FAIL" not in log and "Fatal error" not in log
assert re.findall(r"Rejected attempt=(\d+) reason=([^\r\n]+)", log) == [
    ("1", "Missing room"), ("3", "Obstructed socket"), ("5", "Stalled callback"), ("7", "Cancelled after detach")]
for marker in ("Dash plane", "Asymmetric nav ready", "Discarded callback token=7 active=8"):
    assert log.count(marker) == 1, marker
ready = re.findall(r"Ready both directions attempt=(\d+) route=(\d) recovery=(\d)", log)
assert ready == [("0", "0", "0")] + [(str(i), "0", "1") for i in (2, 4, 6, 8)] + [
    ("9", "1", "0"), ("10", "0", "0")], ready
samples = [dict(re.findall(r"(\w+)=([^ ]+)", line)) for line in log.splitlines() if "Sample world=" in line]
assert len({(s["world"], s["pawn"]) for s in samples}) == 1
assert all(s["floor"] == "1" and abs(float(s["z"]) - 90) < 5 for s in samples)
assert {s["leg"] for s in samples} == set("0123456789")
assert max(float(s["d"]) for s in samples) > 6440 and float(samples[-1]["d"]) < -300
for s in samples:
    if int(s["attempt"]) % 2 == 1 and int(s["attempt"]) <= 7:
        assert s["rear"] == s["front"] == "0" and float(s["d"]) >= 4854
frames = [float(s["dt"]) * 1000 for s in samples if s["leg"] != "0" or float(s["d"]) > -500]
sizes = set()
pictures = list((args.session / "Captures").glob("*.png"))
assert len(pictures) == 10
for image in pictures:
    header = image.read_bytes()[:24]
    assert header[:8] == b"\x89PNG\r\n\x1a\n"
    sizes.add(struct.unpack(">II", header[16:]))
print(json.dumps(dict(samples=len(samples), world=samples[0]["world"], pawn=samples[0]["pawn"],
                      movingWindowMedianMs=statistics.median(frames), p95Ms=statistics.quantiles(frames, n=20)[18],
                      maxMs=max(frames), captures=len(pictures), sizes=list(sizes))))
