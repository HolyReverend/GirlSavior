"""Run independent Win64 Development processes for the Step 55 save handoff."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import time
import uuid

GAME = Path(__file__).resolve().parents[1]
HANDOFF = GAME / "Saved/Step54Evidence/E1Camp/Saved/SaveGames"


def fingerprint(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def inventory(root):
    return {p.name: [p.stat().st_size, fingerprint(p)] for p in (root / "Saved/SaveGames").glob("*") if p.is_file()}


def run(exe, label):
    output = GAME / "Saved/Step55Evidence" / label
    root = GAME / "Saved/Seamless55" / label
    if output.exists() or root.exists():
        raise ValueError("Choose a fresh run label.")
    output.mkdir(parents=True)
    root.mkdir(parents=True)
    records = {"binary": str(exe), "sha256": fingerprint(exe), "runs": []}

    def launch(user, name, args, expected, unchanged=False):
        user.mkdir(exist_ok=True)
        log = output / (name + ".log")
        argv = [str(exe), "-unattended", "-NullRHI", "-nosound", "-nosplash", "-NoCrashDialog", "-ForceLogFlush",
                "-culture=ru", "-UserDir=" + str(user), "-abslog=" + str(log), *args]
        before = inventory(user)
        start = time.monotonic()
        result = subprocess.run(argv, cwd=exe.parent, timeout=160, creationflags=subprocess.CREATE_NO_WINDOW,
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        lines = log.read_text(encoding="utf-8", errors="replace").splitlines()
        markers = [line for line in lines if "GS55_" in line or "EPOCH54 " in line]
        after = inventory(user)
        passed = (result.returncode == 0 and sum(expected in s for s in markers) == 1
                  and (not unchanged or before == after)
                  and not any("Fatal error" in s or "Ensure condition failed" in s for s in lines))
        records["runs"].append(dict(name=name, args=argv, before=before, after=after, markers=markers, exit=result.returncode,
                                    seconds=round(time.monotonic() - start, 3), passed=passed))
        (output / "Verdict.json").write_text(json.dumps(records, ensure_ascii=False, indent=2), encoding="utf-8")
        print(name, passed, *markers[-2:], flush=True)
        return passed

    # Work on an exact copy. The epoch-1 source survives step-specific build cleanup.
    user = root / "Camp54"
    shutil.copytree(HANDOFF, user / "Saved/SaveGames")
    ok = launch(user, "OldCamp", ["-Passage54Check=Continue"], "EPOCH54 PASS mode=Continue camp=1", True)
    if ok:
        ok &= launch(user, "NewCamp", ["-Passage54Check=NewGame"], "EPOCH54 PASS mode=NewGame camp=1")
        ok &= launch(user, "NewCampCold", ["-Passage54Check=Continue"], "EPOCH54 PASS mode=Continue camp=1", True)
    for case, modes, flag, marker in [
        ("Disk", ("Lost", "Recover"), "-GirlSaviorWeaponTestProfile=", "GS55_DISK_PASS"),
        ("Capacity", ("Write", "Read"), "-GS55CapacityId=", "GS55_CAPACITY_PASS"),
    ]:
        key = uuid.uuid4().hex
        for index, mode in enumerate(modes):
            if not launch(root / ("GS55" + case + "-" + key), case + mode,
                          [flag + key, "-GS55" + case + "=" + mode], marker + " mode=" + mode, index == 1):
                ok = False
                break
    return ok and fingerprint(exe) == records["sha256"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--label", required=True)
    args = parser.parse_args()
    path = args.exe.resolve(strict=True)
    if not re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9_-]*", args.label) or not path.as_posix().endswith("/GirlSavior/Binaries/Win64/GirlSavior.exe"):
        parser.error("Use a fresh short label and the inner Development executable.")
    raise SystemExit(0 if run(path, args.label) else 1)
