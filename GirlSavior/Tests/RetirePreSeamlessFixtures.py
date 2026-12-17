"""Prepare and replay an exact offline retirement plan for historical save copies."""

import argparse
from contextlib import ExitStack, contextmanager
import ctypes
from ctypes import wintypes
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import tempfile

from InventoryPreSeamlessStores import REPARSE, SLOT


SAVED = Path(__file__).resolve().parents[1] / "Saved"
OFFLINE = SAVED / "Step54Evidence" / "Offline"
BASELINE = SAVED / "Step54Evidence" / "OldStores" / "Manifest.json"
LEGACY_RUNS = Path("Step54Evidence/LegacyRuns")
LEGACY_BASELINE = OFFLINE / "LegacyRunsInventory.json"
ALIASES = {
    Path(r"CampConstruction\19D\Witness\ZeroControls01\Seed\User\ConstructionZeroFixture.sav"),
    Path(r"HeroWeaponProgression\16A\V7EditorBaseline\Retained\CampaignTest_C752B617413D5E7063D53DBF6AE14FBA_A.generation-14.sav"),
    Path(r"HeroWeaponProgression\16A\V7EditorBaseline\Retained\CampaignTest_C752B617413D5E7063D53DBF6AE14FBA_B.generation-13.sav"),
    Path(r"TechnicalRefactor\DebtStep1Work\OldPairSource.sav"),
}
WIN = ctypes.WinDLL("kernel32", use_last_error=True)
WIN.CreateMutexW.argtypes = [ctypes.c_void_p, wintypes.BOOL, wintypes.LPCWSTR]
WIN.CreateMutexW.restype = wintypes.HANDLE
WIN.ReleaseMutex.argtypes = [wintypes.HANDLE]
WIN.CloseHandle.argtypes = [wintypes.HANDLE]
WIN.MoveFileExW.argtypes = [wintypes.LPCWSTR, wintypes.LPCWSTR, wintypes.DWORD]
WIN.CreateToolhelp32Snapshot.argtypes = [wintypes.DWORD, wintypes.DWORD]
WIN.CreateToolhelp32Snapshot.restype = wintypes.HANDLE


class ProcessEntry(ctypes.Structure):
    _fields_ = [
        ("size", wintypes.DWORD), ("usage", wintypes.DWORD), ("id", wintypes.DWORD),
        ("heap_id", ctypes.c_size_t), ("module_id", wintypes.DWORD),
        ("thread_count", wintypes.DWORD), ("parent_id", wintypes.DWORD),
        ("base_priority", wintypes.LONG), ("flags", wintypes.DWORD),
        ("image", wintypes.WCHAR * 260),
    ]


WIN.Process32FirstW.argtypes = [wintypes.HANDLE, ctypes.POINTER(ProcessEntry)]
WIN.Process32NextW.argtypes = WIN.Process32FirstW.argtypes


def check_plain_path(path):
    for part in reversed((path, *path.parents)):
        try:
            attributes = part.lstat()
        except FileNotFoundError:
            continue
        if attributes.st_file_attributes & REPARSE:
            raise ValueError(f"Reparse point: {part}")
        if part == path and stat.S_ISREG(attributes.st_mode) and attributes.st_nlink != 1:
            raise ValueError(f"Hard-linked file: {part}")


def eligible_path(relative):
    if relative.is_absolute() or relative.drive or any(
        part in (".", "..") or ":" in part or part.endswith((" ", "."))
        for part in relative.parts
    ):
        raise ValueError(f"Unsafe manifest path: {relative}")
    if relative.is_relative_to(LEGACY_RUNS):
        return (SLOT.fullmatch(relative.name)
                or relative.parent.name == "ObservedBanks"
                and re.fullmatch(r"Generation-[1-9][0-9]*\.sav", relative.name))
    return len(relative.parts) > 1 and relative.parts[0].casefold() not in {
        "savegames", "step54evidence", "seamless54"
    } and (SLOT.fullmatch(relative.name) or relative in ALIASES)


def describe(root, relative):
    file = root / relative
    check_plain_path(file)
    with file.open("rb") as source:
        before = os.fstat(source.fileno())
        header = source.read(40)
        schema = int.from_bytes(header[4:8], "little")
        generation = int.from_bytes(header[8:16], "little")
        slot = SLOT.fullmatch(relative.name)
        prefix, history, bank = slot.groups() if slot else ("", None, "")
        if history and not prefix.startswith("Weapon") and header[:4] == b"GSH1" and len(header) >= 20:
            order = 2
        elif not history and prefix.startswith("Weapon") and header[:4] == b"GVAS":
            if b"/Script/GirlSavior.GirlSaviorWeaponSaveGame" not in source.read(32768):
                raise ValueError(f"Unverified Unreal save class: {relative}")
            order = 0
            prefix = prefix.replace("WeaponProfile", "Campaign", 1).replace("WeaponPlaytest", "CampaignPlaytest", 1)
        elif not history and not prefix.startswith("Weapon") and header[:4] == b"GSAV" and 1 <= schema <= 20 and generation and len(header) == 40:
            order = 1
        else:
            return None
        source.seek(0)
        digest = hashlib.file_digest(source, "sha256").hexdigest()
        after = os.fstat(source.fileno())
        if (before.st_size, before.st_mtime_ns) != (after.st_size, after.st_mtime_ns):
            raise OSError(f"File changed while hashing: {file}")
    return dict(path=str(relative), size=after.st_size, sha256=digest, prefix=prefix,
                order=order, generation=generation if order == 1 else 0)


def enumerate_slot_paths(root):
    listing = subprocess.run(
        ["rg", "--files", "--hidden", "--no-ignore", "-g", "*.sav",
         "-g", "!**/site-packages/**"],
        cwd=root, capture_output=True, encoding="utf-8"
    )
    if listing.returncode not in (0, 1) or listing.stderr:
        raise OSError(listing.stderr or f"rg exit {listing.returncode}")
    return {relative for line in listing.stdout.splitlines()
            if eligible_path(relative := Path(line))}


@contextmanager
def lease(name):
    ctypes.set_last_error(0)
    handle = WIN.CreateMutexW(None, True, name)
    status = ctypes.get_last_error()
    if not handle:
        raise ctypes.WinError(status)
    if status == 183:
        WIN.CloseHandle(handle)
        raise RuntimeError(f"Writer or reset owns {name}")
    try:
        yield
    finally:
        WIN.ReleaseMutex(handle)
        WIN.CloseHandle(handle)


def campaign_lease(directory, prefix):
    canonical = str(directory.resolve(strict=True))
    if not canonical.startswith("\\\\?\\"):
        canonical = ("\\\\?\\UNC\\" + canonical[2:]
                     if canonical.startswith("\\\\") else "\\\\?\\" + canonical)
    key = f"{canonical.replace(chr(92), '/')}/{prefix}".upper()
    return "Global\\GirlSaviorCampaign_" + hashlib.sha1(key.encode("utf-8")).hexdigest().upper()


def check_processes():
    snapshot = WIN.CreateToolhelp32Snapshot(0x2, 0)  # TH32CS_SNAPPROCESS
    if snapshot == ctypes.c_void_p(-1).value:
        raise ctypes.WinError(ctypes.get_last_error())
    offenders = []
    entry = ProcessEntry()
    entry.size = ctypes.sizeof(entry)
    try:
        if not WIN.Process32FirstW(snapshot, ctypes.byref(entry)):
            raise ctypes.WinError(ctypes.get_last_error())
        while True:
            if any(name in entry.image.casefold() for name in ("unrealeditor", "girlsavior")):
                offenders.append(entry.image)
            if not WIN.Process32NextW(snapshot, ctypes.byref(entry)):
                if ctypes.get_last_error() != 18:  # ERROR_NO_MORE_FILES
                    raise ctypes.WinError(ctypes.get_last_error())
                break
    finally:
        WIN.CloseHandle(snapshot)
    if offenders:
        raise RuntimeError(f"Close GirlSavior and Unreal processes first: {offenders}")


def publish(path, value):
    with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", dir=path.parent, delete=False) as out:
        json.dump(value, out, indent=2)
        out.flush()
        os.fsync(out.fileno())
    # WRITE_THROUGH, plus REPLACE_EXISTING to publish the completion record.
    if not WIN.MoveFileExW(out.name, str(path), 0x8 | 0x1):
        raise ctypes.WinError(ctypes.get_last_error())
    if load(path) != value:
        raise OSError(f"Journal verification failed: {path}")


def load(path):
    check_plain_path(path)
    return json.loads(path.read_text(encoding="utf-8-sig"))


def baseline_paths(root, baseline):
    matching = [store for store in load(baseline) if Path(store["root"]) == root]
    if len(matching) != 1 or matching[0]["status"] != "scanned":
        raise ValueError("A complete inventory for the exact root is required.")
    known = {relative for item in matching[0]["entries"]
             if eligible_path(relative := Path(item["path"]))}
    if root == SAVED:
        for item in matching[0]["entries"]:
            relative = Path(item["path"])
            if relative not in known:
                continue
            path = root / relative
            check_plain_path(path)
            if path.exists():
                info = path.stat()
                with path.open("rb") as stream:
                    same_header = stream.read(8).hex() == item["header_hex"]
                if (info.st_size, info.st_mtime_ns) != (item["bytes"], item["modified_ns"]) or not same_header:
                    raise ValueError(f"Changed since pre-transition inventory: {relative}")
        known.update(path for raw in load(LEGACY_BASELINE)
                     if (path := Path(raw)).is_relative_to(LEGACY_RUNS) and eligible_path(path))
    return known


def run(root, baseline, journal, apply=False):
    check_plain_path(root)
    check_plain_path(journal)
    known = baseline_paths(root, baseline)
    if not apply:
        current = enumerate_slot_paths(root)
        entries = [item for path in sorted(known & current) if (item := describe(root, path))]
        return dict(version=1, root=str(root), status="review", entries=entries,
                    excluded=[str(path) for path in sorted(current - {Path(item["path"]) for item in entries})])

    plan = load(journal)
    if plan["version"] != 1 or Path(plan["root"]) != root or plan["status"] not in {"review", "pending", "complete"}:
        raise ValueError("Invalid retirement journal")
    entries = plan["entries"]
    paths = {Path(item["path"]) for item in entries}
    if not paths <= known or len(paths) != len(entries):
        raise ValueError("Plan includes an unknown or duplicate owner")
    with ExitStack() as locks:
        locks.enter_context(lease("Global\\GirlSaviorOfflineRetirement_" +
                                  hashlib.sha1(str(root).upper().encode()).hexdigest()))
        check_processes()
        current = enumerate_slot_paths(root)
        unplanned = current - paths
        changed_exclusions = unplanned - {Path(path) for path in plan["excluded"]}
        if changed_exclusions or any(path in known and describe(root, path) for path in unplanned):
            raise RuntimeError(f"Old files appeared outside the approved plan: {sorted(changed_exclusions)}")
        for name in sorted({campaign_lease(root / Path(item["path"]).parent, "GirlSaviorEpochBarrier")
                            for item in entries if Path(item["path"]) in current}):
            locks.enter_context(lease(name))
        for name in sorted({campaign_lease(root / Path(item["path"]).parent, item["prefix"])
                            for item in entries if Path(item["path"]) in current and item["prefix"]}):
            locks.enter_context(lease(name))
        check_processes()
        if enumerate_slot_paths(root) != current:
            raise RuntimeError("Save files changed while acquiring leases")
        if plan["status"] == "complete":
            if paths & current:
                raise RuntimeError("Retired old files reappeared after completion")
            return plan
        if plan["status"] == "review" and not paths <= current:
            raise RuntimeError("Files disappeared before the pending journal was published")
        for item in entries:
            path = Path(item["path"])
            if path in current and describe(root, path) != item:
                raise RuntimeError(f"File changed since the approved plan: {path}")
        plan["status"] = "pending"
        publish(journal, plan)
        for item in sorted(entries, key=lambda item: (item["order"], item["generation"], item["path"])):
            path = Path(item["path"])
            if path not in current:
                continue
            if describe(root, path) != item:
                raise RuntimeError(f"File changed before deletion: {path}")
            (root / path).unlink()
        if enumerate_slot_paths(root) != unplanned:
            raise RuntimeError("The final inventory differs from the planned survivors")
        plan["status"] = "complete"
        publish(journal, plan)
        return plan


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--synthetic", type=Path, help="Disposable root inside the Offline evidence directory")
    parser.add_argument("--apply", action="store_true", help="Apply a previously reviewed plan")
    parser.add_argument("journal", type=Path, help="Plan/journal file inside the Offline evidence directory")
    args = parser.parse_args()
    journal = args.journal.absolute()
    check_plain_path(journal)
    if journal.resolve().parent != OFFLINE:
        parser.error("The journal must be directly inside the Offline evidence directory.")
    root = args.synthetic.resolve() if args.synthetic else SAVED
    if args.synthetic and (root.parent != OFFLINE or not root.name.startswith("Synthetic-")):
        parser.error("A synthetic root must be a Synthetic-* child of the Offline evidence directory.")
    baseline = root / "Inventory.json" if args.synthetic else BASELINE
    if not args.apply and (journal.exists() or journal.suffix != ".json"):
        parser.error("Preparation requires a new .json journal path.")
    report = run(root, baseline, journal, args.apply)
    if not args.apply:
        publish(journal, report)
    print(json.dumps({key: len(value) if isinstance(value, list) else value
                      for key, value in report.items()}, indent=2))
