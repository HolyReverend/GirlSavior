"""Verify the Win64 campaign reset using generated, disposable Windows profiles.

Run on Windows with Python 3 and the inner Win64 Development GirlSavior.exe.
Every invocation requires a new label. The game creates all valid banks through New Game.
"""

import argparse
import configparser
import contextlib
import ctypes
import datetime as dt
import hashlib
import json
import os
import re
import struct
import subprocess
import time
import zlib
from pathlib import Path


PROJECT = Path(__file__).resolve().parents[1]
PROFILE_ROOT = PROJECT / "Saved" / "Seamless54" / "ResetQA"
EVIDENCE_ROOT = PROJECT / "Saved" / "Step54Evidence" / "ResetQA"
MARKER = "GirlSaviorEpoch1.state"
PENDING = b"GirlSaviorEpoch1 pending\n"
COMPLETE = b"GirlSaviorEpoch1 complete\n"
BANK_A, BANK_B = "Campaign_A.sav", "Campaign_B.sav"
LEGACY_A, LEGACY_B = "WeaponProfile_A.sav", "WeaponProfile_B.sav"
HISTORY = "Campaign_H_" + ("a9" * 32) + "_A.sav"
OLD_FILES = (LEGACY_A, LEGACY_B, BANK_B, BANK_A, HISTORY)
SETTINGS_SECTION = "/Script/GirlSavior.GirlSaviorGameUserSettings"
SETTINGS = (b"[/Script/GirlSavior.GirlSaviorGameUserSettings]\r\nVersion=5\r\nOverallVolume=37\r\n"
            b"StoryCharactersPerSecond=31\r\n"
            b"[EpochFixture]\r\nSettingSentinel=2f15a86d\r\n")
UNRELATED = b"Unrelated game or unsupported key sentinel\r\n"


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def write_json(path, record):
    path.write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def legacy_bank(generation):
    # Sufficient old header for reset classification, intentionally not a playable save.
    return struct.pack("<4sIq", b"GSAV", 20, generation) + b"\0" * 24


def weapon_profile(label):
    return b"GVAS\x03\0\0\0/Script/GirlSavior.GirlSaviorWeaponSaveGame\0" + label.encode("ascii")


@contextlib.contextmanager
def locked_file(path):
    """Keep an open handle with no read, write or delete sharing."""
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    open_file = kernel.CreateFileW
    open_file.argtypes = [ctypes.c_wchar_p, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_void_p,
                          ctypes.c_uint32, ctypes.c_uint32, ctypes.c_void_p]
    open_file.restype = ctypes.c_void_p
    close_handle = kernel.CloseHandle
    close_handle.argtypes = [ctypes.c_void_p]
    close_handle.restype = ctypes.c_int
    handle = open_file(str(path), 0x80000000, 0, None, 3, 0x80, None)
    if handle == ctypes.c_void_p(-1).value:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        yield
    finally:
        close_handle(handle)


class Fixture:
    def __init__(self, base, name, persisted_settings=None):
        self.user = base / name / "GirlSavior"
        self.save = self.user / "Saved" / "SaveGames"
        self.user.mkdir(parents=True)
        self.settings = self.user / "Saved" / "Config" / "Windows" / "GameUserSettings.ini"
        self.persisted_settings = persisted_settings
        self.settings.parent.mkdir(parents=True)
        self.settings.write_bytes(persisted_settings if persisted_settings is not None else SETTINGS)
        other_game = self.user.parent / "OtherGame" / "Saved" / "SaveGames" / BANK_A
        self.sentinels = {other_game: UNRELATED}
        for path, data in self.sentinels.items():
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)

    def add(self, files):
        self.save.mkdir(parents=True, exist_ok=True)
        for name, data in files.items():
            (self.save / name).write_bytes(data)

    def add_unrelated(self):
        files = {
            "OtherGame.sav": UNRELATED,
            "Campaign_H_not-a-digest_A.sav": UNRELATED,
            "Campaign_A.sav.disabled": UNRELATED,
        }
        self.add(files)
        self.sentinels.update((self.save / name, data) for name, data in files.items())

    def add_old(self):
        self.add({
            LEGACY_A: weapon_profile("legacy-a"),
            LEGACY_B: weapon_profile("legacy-b"),
            BANK_B: legacy_bank(3),
            BANK_A: legacy_bank(7),
            HISTORY: b"GSH1 synthetic retired history",
        })

    def verify_sentinels(self):
        require(self.settings.is_file(), f"Settings disappeared: {self.settings}")
        raw = self.settings.read_bytes()
        settings = configparser.ConfigParser(interpolation=None, strict=False)
        settings.read_string(raw.decode("utf-8-sig"))
        require(settings.getint(SETTINGS_SECTION, "OverallVolume") == 37
                and settings.getint(SETTINGS_SECTION, "StoryCharactersPerSecond") == 31
                and settings.get("EpochFixture", "SettingSentinel") == "2f15a86d",
                "Persisted settings preferences changed")
        # UE normalizes a seed INI on its first load. Later runs start from the actual persisted form.
        if self.persisted_settings is not None:
            require(raw == self.persisted_settings, f"Persisted settings bytes changed: {self.settings}")
        self.persisted_settings = raw
        for path, data in self.sentinels.items():
            require(path.is_file() and path.read_bytes() == data, f"Sentinel changed: {path}")

    def marker(self):
        path = self.save / MARKER
        return path.read_bytes() if path.is_file() else b""

    def old_files(self):
        return {name for name in OLD_FILES if (self.save / name).exists()}

    def new_banks(self):
        return {path.name: path.read_bytes() for path in sorted(self.save.glob("E1_Campaign_?.sav"))}

    def verify_empty(self):
        require(not self.new_banks(), "A campaign bank was created before New Game")
        require(not list(self.save.glob("E1_Campaign_H_*.sav")), "Unexpected new campaign history")

    def snapshot(self):
        rows = {}
        for path in sorted(self.save.iterdir()) if self.save.is_dir() else []:
            if not path.is_file() or path.suffix not in (".sav", ".state", ".disabled"):
                continue
            try:
                data = path.read_bytes()
            except PermissionError:
                rows[path.name] = {"unreadable": True}
                continue
            row = {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest(),
                   "magic": data[:4].hex()}
            if data.startswith(b"GSAV") and len(data) >= 16:
                row["schema"], row["generation"] = struct.unpack_from("<Iq", data, 4)
            if data.startswith(b"GSE1") and len(data) >= 24 and data[8:12] == b"GSAV":
                row["epoch"] = struct.unpack_from("<I", data, 4)[0]
                row["schema"], row["generation"] = struct.unpack_from("<Iq", data, 12)
                row["campaignIdWordsLE"] = data[24:40].hex()
            if path.name == MARKER:
                row["text"] = data.decode("ascii", errors="backslashreplace")
            rows[path.name] = row
        for path in (*self.sentinels, self.settings):
            if path.parent != self.save:
                rows[str(path.relative_to(self.user.parent))] = (
                    {"bytes": path.stat().st_size, "sha256": digest(path)} if path.exists() else {"missing": True})
        return rows


def retired_envelope(banks):
    retired = bytearray(newest_bank(banks)[8:])
    struct.pack_into("<I", retired, 4, 20)
    struct.pack_into("<I", retired, 36, zlib.crc32(retired[40:], zlib.crc32(retired[:36])))
    return bytes(retired)


def newest_bank(banks):
    require(bool(banks), "New Game did not create an epoch campaign bank")
    for name, data in banks.items():
        require(name in ("E1_Campaign_A.sav", "E1_Campaign_B.sav"), f"Unexpected new bank {name}")
        require(len(data) > 48 and data[:12] == b"GSE1\x01\0\0\0GSAV", f"Wrong epoch envelope in {name}")
        require(struct.unpack_from("<I", data, 12)[0] == 21, f"Unexpected campaign schema in {name}")
        require(struct.unpack_from("<q", data, 16)[0] > 0 and any(data[24:40]), f"Missing campaign identity in {name}")
    return max(banks.values(), key=lambda data: struct.unpack_from("<q", data, 16)[0])


class Matrix:
    def __init__(self, executable, label, timeout):
        self.exe = executable.resolve(strict=True)
        require(self.exe.as_posix().lower().endswith("/girlsavior/binaries/win64/girlsavior.exe"),
                "Use the inner Win64 Development executable")
        self.label_evidence = EVIDENCE_ROOT / label
        self.label_profiles = PROFILE_ROOT / label
        require(self.label_profiles.resolve() == self.label_profiles and self.label_evidence.resolve() == self.label_evidence,
                "Disposable roots must resolve under the declared workspace paths")
        require(not self.label_evidence.exists() and not self.label_profiles.exists(), "Use a fresh run label")
        self.label_evidence.mkdir(parents=True)
        self.label_profiles.mkdir(parents=True)
        self.sha256 = digest(self.exe)
        self.timeout = timeout
        self.launches = []
        self.case_verdicts = {}
        self.settings_template = None
        write_json(self.label_evidence / "Package.json", {
            "exe": str(self.exe), "sha256": self.sha256,
            "revision": subprocess.check_output(["git", "-C", str(PROJECT), "rev-parse", "HEAD"], text=True).strip(),
            "profileRoot": str(self.label_profiles), "epoch": 1, "schema": 21,
        })

    def prepare_launch(self, fixture, name, mode, extra):
        folder = self.label_evidence / fixture.user.parent.name / name
        folder.mkdir(parents=True)
        arguments = [str(self.exe), "-unattended", "-NoSound", "-NullRHI", "-NoCrashDialog", "-ForceLogFlush",
                     f"-UserDir={fixture.user}", f"-abslog={folder / 'Game.log'}", f"-Passage54Check={mode}", *extra]
        write_json(folder / "Launch.json", {"arguments": arguments, "before": fixture.snapshot()})
        stdout = (folder / "Stdout.txt").open("wb")
        stderr = (folder / "Stderr.txt").open("wb")
        start = time.monotonic()
        try:
            process = subprocess.Popen(arguments, cwd=self.exe.parent, stdout=stdout, stderr=stderr,
                                       creationflags=subprocess.CREATE_NO_WINDOW)
        finally:
            stdout.close()
            stderr.close()
        return process, folder, start

    def finish_launch(self, fixture, name, mode, launch, interrupt=None):
        process, folder, start = launch
        timed_out = False
        try:
            process.wait(self.timeout)
        except subprocess.TimeoutExpired:
            timed_out = True
            process.kill()
            process.wait()
        log_path = folder / "Game.log"
        log = log_path.read_text(encoding="utf-8", errors="replace") if log_path.is_file() else ""
        markers = [line.strip() for line in log.splitlines() if "EPOCH54 " in line]
        expected = f"EPOCH54 INTERRUPT step={interrupt}" if interrupt is not None else f"EPOCH54 PASS mode={mode}"
        expected_count = sum(bool(re.search(re.escape(expected) + r"(?:\s|$)", line)) for line in markers)
        reached_camp = mode in ("Create", "Continue", "NewGame")
        expected_continue = int(mode in ("Continue", "NewGame", "Hold"))
        menu_check = any(f"EPOCH54 menu continue={expected_continue} " in line for line in markers)
        camp_check = any(f"EPOCH54 PASS mode={mode} camp={int(reached_camp)}" in line for line in markers)
        map_loads = re.findall(r"LogLoad: LoadMap: ([^?\s]+)", log)
        travel_check = ("/Game/Maps/MainMenu" in map_loads
                        and ("/Game/Maps/TestMaps/CampPrototype" in map_loads) == reached_camp)
        success = (not timed_out and expected_count == 1
                   and not any("EPOCH54 FAIL" in line for line in markers)
                   and (not any("EPOCH54 PASS" in line for line in markers)
                        if interrupt is not None else process.returncode == 0 and menu_check and camp_check and travel_check))
        verdict = {
            "case": fixture.user.parent.name, "name": name, "mode": mode, "interrupt": interrupt,
            "pid": process.pid, "processExit": process.returncode, "timedOut": timed_out,
            "seconds": round(time.monotonic() - start, 3), "expected": expected,
            "matched": expected_count, "markers": markers, "mapLoads": map_loads,
            "after": fixture.snapshot(), "pass": success,
        }
        write_json(folder / "Verdict.json", verdict)
        self.launches.append(verdict)
        require(success, f"{fixture.user.parent.name}/{name}: expected {expected}, exit {process.returncode}")
        fixture.verify_sentinels()

    def run(self, fixture, name, mode, *, extra=(), interrupt=None):
        arguments = [*extra]
        if interrupt is not None:
            arguments.append(f"-Passage54Interrupt={interrupt}")
        self.finish_launch(fixture, name, mode, self.prepare_launch(fixture, name, mode, arguments), interrupt)

    def verify_complete(self, fixture):
        require(fixture.marker() == COMPLETE, "Expected the exact completed epoch marker")
        require(not fixture.old_files(), f"Old keys remain: {sorted(fixture.old_files())}")

    def verify_stable(self, fixture, banks, mode):
        for index in (1, 2):
            self.run(fixture, f"Cold{index}", mode)
            self.verify_complete(fixture)
            require(fixture.new_banks() == banks, f"Cold launch {index} changed the new bank bytes")

    def empty_factory(self, fixture):
        require(not fixture.save.exists(), "Missing-root fixture already has a SaveGames directory")
        self.run(fixture, "Empty", "Empty")
        self.settings_template = fixture.persisted_settings
        self.verify_complete(fixture)
        fixture.verify_empty()
        self.run(fixture, "Create", "Create")
        original_banks = fixture.new_banks()
        original = newest_bank(original_banks)
        self.verify_stable(fixture, original_banks, "Continue")
        self.run(fixture, "NewGame", "NewGame")
        replacement_banks = fixture.new_banks()
        replacement = newest_bank(replacement_banks)
        require(original[24:40] != replacement[24:40], "New Game used the previous campaign ID")
        self.verify_complete(fixture)
        self.run(fixture, "ReopenNewGame", "Continue")
        require(fixture.new_banks() == replacement_banks, "Reopening New Game changed its banks")

    def clean_old(self, fixture, files):
        fixture.add(files)
        require(fixture.marker() == b"", "Clean fixture has an epoch marker")
        self.run(fixture, "Reset", "Empty")
        self.verify_complete(fixture)
        fixture.verify_empty()
        self.verify_stable(fixture, {}, "Empty")

    def restore_mixed(self, fixture, factory, *, torn=False):
        fresh_banks = factory.new_banks()
        old_playable = retired_envelope(fresh_banks)
        fixture.add_unrelated()
        fixture.add_old()
        fixture.add({BANK_A: old_playable, **fresh_banks})
        if torn:
            fixture.add({MARKER: b"GirlSaviorEpoch1 pen"})
        self.run(fixture, "Reconcile", "Continue")
        self.verify_complete(fixture)
        require(fixture.new_banks() == fresh_banks, "Reconciliation modified the valid new bank")
        self.verify_stable(fixture, fresh_banks, "Continue")

    def after_late_copy(self, fixture, factory):
        fixture.add_unrelated()
        self.run(fixture, "FinishReset", "Empty")
        self.verify_complete(fixture)
        old_playable = retired_envelope(factory.new_banks())
        late_profile = weapon_profile("late")
        fixture.add({BANK_A: old_playable, LEGACY_A: late_profile})
        for index in (1, 2):
            self.run(fixture, f"ColdWithOld{index}", "Empty")
            fixture.verify_empty()
            require(fixture.marker() == COMPLETE, "A late copy reopened the completed epoch")
            require((fixture.save / BANK_A).read_bytes() == old_playable, "The late old bank was rewritten or deleted")
            require((fixture.save / LEGACY_A).read_bytes() == late_profile, "The late import source changed")

    def unknown_owner(self, fixture, name, data):
        fixture.add_unrelated()
        fixture.add({name: data})
        self.run(fixture, "RefusesUnknownOwner", "Blocked")
        require((fixture.save / name).read_bytes() == data, "Unknown-owner file changed")
        require(fixture.marker() != COMPLETE, "Unknown ownership allowed reset completion")
        fixture.verify_empty()

    def damaged_bank_removed_first(self, fixture, factory, damaged_name):
        valid_name = BANK_B if damaged_name == BANK_A else BANK_A
        valid_bank = retired_envelope(factory.new_banks())
        valid_generation = struct.unpack_from("<q", valid_bank, 8)[0]
        damaged_bank = bytearray(valid_bank)
        struct.pack_into("<q", damaged_bank, 8, valid_generation + 1)
        damaged_bank[-1] ^= 0xA5
        fixture.add({valid_name: valid_bank, damaged_name: damaged_bank})
        self.run(fixture, "InterruptAfterFirstRemoval", "Empty",
                 extra=("-Passage54Synthetic",), interrupt=1)
        require(fixture.old_files() == {valid_name},
                f"Expected damaged {damaged_name} to be removed before valid {valid_name}")
        require((fixture.save / valid_name).read_bytes() == valid_bank, "Valid old bank changed before its removal")
        require(fixture.marker().startswith(PENDING), "Ordered interruption lost the pending marker")
        fixture.verify_empty()
        self.run(fixture, "FinishReset", "Empty")
        self.verify_complete(fixture)
        self.verify_stable(fixture, {}, "Empty")

    def interrupted(self, fixture, step):
        fixture.add_unrelated()
        fixture.add_old()
        require(fixture.old_files() == set(OLD_FILES), "Interruption fixture old keys do not match")
        self.run(fixture, f"Interrupt{step}", "Empty", extra=("-Passage54Synthetic",), interrupt=step)
        fixture.verify_empty()
        deleted = min(step, len(OLD_FILES))
        require(fixture.old_files() == set(OLD_FILES[deleted:]),
                f"Step {step} removed keys out of order or count: {sorted(fixture.old_files())}")
        marker = fixture.marker()
        if step == len(OLD_FILES) + 2:
            require(marker == COMPLETE, "Post-completion interruption must retain completion")
        else:
            require(marker.startswith(PENDING), "Interrupted reset lost its pending marker")
            for name in OLD_FILES:
                require(name.removesuffix(".sav").encode() in marker, f"Pending manifest omitted {name}")
        self.run(fixture, "Retry", "Empty")
        self.verify_complete(fixture)
        self.verify_stable(fixture, {}, "Empty")

    def locked_old(self, fixture):
        fixture.add_unrelated()
        fixture.add_old()
        with locked_file(fixture.save / BANK_A):
            self.run(fixture, "Blocked", "Blocked")
        require((fixture.save / BANK_A).read_bytes() == legacy_bank(7), "Locked old bank changed")
        require((fixture.save / HISTORY).is_file(), "History was removed while an old bank remained")
        require(fixture.marker().startswith(PENDING), "Locked reset lost its pending marker")
        fixture.verify_empty()
        self.run(fixture, "Retry", "Empty")
        self.verify_complete(fixture)
        self.verify_stable(fixture, {}, "Empty")

    def replaced_pending_bank(self, fixture):
        fixture.add_unrelated()
        fixture.add_old()
        self.run(fixture, "Interrupt1", "Empty", extra=("-Passage54Synthetic",), interrupt=1)
        bank = fixture.save / BANK_A
        original = bank.read_bytes()
        prior_stat = bank.stat()
        replacement = original[:-1] + b"X"
        bank.write_bytes(replacement)
        os.utime(bank, ns=(prior_stat.st_atime_ns, prior_stat.st_mtime_ns))
        require(bank.stat().st_mtime_ns == prior_stat.st_mtime_ns and bank.stat().st_size == prior_stat.st_size,
                "Could not preserve the replaced bank's fixture metadata")
        previous_marker = fixture.marker()
        self.run(fixture, "ChangedBankBlocks", "Blocked")
        require(bank.read_bytes() == replacement, "The changed bank was removed or rewritten")
        require(fixture.old_files() == set(OLD_FILES[1:]), "Blocked retry removed a remaining old key")
        require(fixture.marker() == previous_marker, "Blocked retry changed the verified pending marker")
        fixture.verify_empty()
        bank.write_bytes(original)
        os.utime(bank, ns=(prior_stat.st_atime_ns, prior_stat.st_mtime_ns))
        self.run(fixture, "OriginalBytesRestored", "Empty")
        self.verify_complete(fixture)
        self.verify_stable(fixture, {}, "Empty")

    def delayed_readback(self, fixture):
        fixture.add_unrelated()
        fixture.add_old()
        self.run(fixture, "DelayedReadback", "Blocked", extra=("-Passage54Synthetic", "-Passage54DelayReadback"))
        fixture.verify_empty()
        require(not fixture.old_files(), "Readback fault fired before the old keys were removed")
        self.run(fixture, "Retry", "Empty")
        self.verify_complete(fixture)
        self.verify_stable(fixture, {}, "Empty")

    def duplicate_process(self, fixture):
        self.run(fixture, "Create", "Create")
        banks = fixture.new_banks()
        newest_bank(banks)
        owner = self.prepare_launch(fixture, "Owner", "Hold", [])
        process, folder, _ = owner
        try:
            deadline = time.monotonic() + self.timeout
            log = folder / "Game.log"
            while process.poll() is None and time.monotonic() < deadline:
                if log.is_file() and "EPOCH54 HOLDING" in log.read_text(encoding="utf-8", errors="replace"):
                    break
                time.sleep(0.025)
            else:
                raise AssertionError("Owner never signalled a held campaign lease")
            self.run(fixture, "Duplicate", "Blocked")
            require(process.poll() is None, "Duplicate probe did not finish during the owner's lease")
            require(fixture.new_banks() == banks, "Duplicate process changed the owner's existing banks")
        finally:
            self.finish_launch(fixture, "Owner", "Hold", owner)
        self.verify_stable(fixture, banks, "Continue")

    def case(self, name, action):
        fixture = Fixture(self.label_profiles, name, self.settings_template)
        try:
            action(fixture)
            self.case_verdicts[name] = {"pass": True}
            print(f"PASS {name}", flush=True)
        except Exception as error:
            self.case_verdicts[name] = {"pass": False, "error": str(error)}
            print(f"FAIL {name}: {error}", flush=True)
        self.summarize()
        return fixture

    def summarize(self, completed=False):
        record = {"packageSHA256": self.sha256, "packageUnchanged": digest(self.exe) == self.sha256 if completed else None,
                  "cases": self.case_verdicts, "completedLaunches": len(self.launches),
                  "successfulLaunches": sum(verdict["pass"] for verdict in self.launches),
                  "capturedAtUtc": dt.datetime.now(dt.timezone.utc).isoformat()}
        write_json(self.label_evidence / "Matrix.json", record)
        return record

    def run_all(self, group):
        if group in ("all", "lifecycle", "factory", "ordering"):
            factory = self.case("EmptyAndNewGame", self.empty_factory)
        if group in ("all", "lifecycle"):
            self.case("LegacyOnly", lambda f: self.clean_old(f, {LEGACY_B: weapon_profile("legacy")}))
            self.case("OldAOnly", lambda f: self.clean_old(f, {BANK_A: legacy_bank(7)}))
            self.case("OldBOnly", lambda f: self.clean_old(f, {BANK_B: legacy_bank(7)}))
            self.case("DamagedNewerOldBank", lambda f: self.clean_old(f, {BANK_A: legacy_bank(3),
                       BANK_B: legacy_bank(8)[:18]}))
            self.case("OrphanedHistory", lambda f: self.clean_old(f, {HISTORY: b"GSH1 orphan"}))
            self.case("MixedOldAndNew", lambda f: self.restore_mixed(f, factory))
            self.case("TornMarkerWithNew", lambda f: self.restore_mixed(f, factory, torn=True))
            self.case("LateOldCopy", lambda f: self.after_late_copy(f, factory))
        if group in ("all", "ordering"):
            self.case("DamagedHigherGenerationA", lambda f: self.damaged_bank_removed_first(f, factory, BANK_A))
            self.case("DamagedHigherGenerationB", lambda f: self.damaged_bank_removed_first(f, factory, BANK_B))
        if group in ("all", "faults"):
            self.case("UnrelatedAtCampaignKey", lambda f: self.unknown_owner(f, BANK_A, UNRELATED))
            self.case("ForeignGVASSaveClass", lambda f: self.unknown_owner(f, LEGACY_A,
                      b"GVAS\x03\0\0\0/Script/OtherGame.OtherGameSaveGame\0"))
            for step in range(len(OLD_FILES) + 3):
                self.case(f"Interrupt{step}", lambda fixture, step=step: self.interrupted(fixture, step))
            self.case("ReplacedPendingBank", self.replaced_pending_bank)
            self.case("LockedOld", self.locked_old)
            self.case("DelayedReadback", self.delayed_readback)
            self.case("DuplicateProcess", self.duplicate_process)
        result = self.summarize(completed=True)
        return 0 if all(case["pass"] for case in result["cases"].values()) and result["packageUnchanged"] else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True, help="inner Win64 Development GirlSavior.exe")
    parser.add_argument("--label", required=True, help="unused evidence and profile directory label")
    parser.add_argument("--timeout", type=int, default=45, help="maximum seconds for each ordinary launch")
    parser.add_argument("--group", choices=("all", "lifecycle", "faults", "factory", "ordering"), default="all")
    args = parser.parse_args()
    if os.name != "nt":
        parser.error("This matrix uses Windows file-sharing and Win64 builds")
    if not re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9_-]*", args.label):
        parser.error("Use a label with only ASCII letters, digits, hyphens and underscores")
    if args.timeout < 15:
        parser.error("Allow at least 15 seconds for the held-lease probe")
    return Matrix(args.exe, args.label, args.timeout).run_all(args.group)


if __name__ == "__main__":
    raise SystemExit(main())
