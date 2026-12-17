"""Inventory save candidates under explicit GirlSavior roots. Print JSON to stdout."""

import argparse
from collections import Counter
import json
import os
from pathlib import Path
import re
import stat


CAMPAIGN = r"Campaign(?:PIE(?:Playtest)?(?:_[1-9][0-9]*)?|Playtest|Test_[0-9A-Fa-f]{32})?"
LEGACY = r"Weapon(?:Playtest|Profile(?:Test_[0-9A-Fa-f]{32})?)"
SLOT = re.compile(rf"({CAMPAIGN}|{LEGACY})(_H_[0-9a-f]{{64}})?_([AB])\.sav")
REPARSE = getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400)


def inventory(root):
    entries = []
    issues = []
    try:
        if root.lstat().st_file_attributes & REPARSE or root.resolve() != root.absolute():
            return {"root": str(root), "status": "unresolved-link", "entries": entries}
    except FileNotFoundError:
        return {"root": str(root), "status": "absent", "entries": entries}
    except OSError as error:
        return {"root": str(root), "status": "error", "issues": [str(error)], "entries": entries}

    for folder, dirs, names in os.walk(root, onerror=lambda error: issues.append(str(error))):
        for name in sorted(dirs):
            if name.casefold() == "site-packages":
                dirs.remove(name)
                continue
            path = Path(folder, name)
            try:
                if not path.lstat().st_file_attributes & REPARSE:
                    continue
                issues.append(f"Skipped reparse directory: {path}")
            except OSError as error:
                issues.append(str(error))
            dirs.remove(name)

        for name in sorted(names):
            path = Path(folder, name)
            if not re.search(r"\.sav(?:$|\.(?:tmp|bak|pending)$)", name, re.IGNORECASE) and path.parent.name.lower() != "savegames":
                continue
            match = SLOT.fullmatch(name)
            entry = {"path": str(path.relative_to(root)), "role": "unclassified"}
            entries.append(entry)
            try:
                before = path.lstat()
                if before.st_file_attributes & REPARSE or path.resolve() != path.absolute():
                    raise OSError("Unresolved path alias")
                with path.open("rb") as source:
                    header = source.read(8)
                after = path.stat()
                if (before.st_size, before.st_mtime_ns) != (after.st_size, after.st_mtime_ns):
                    raise OSError("File changed during scan")
                entry.update(bytes=after.st_size, modified_ns=after.st_mtime_ns, header_hex=header.hex())
                if match:
                    prefix, history, bank = match.groups()
                    entry.update(prefix=prefix, bank=bank)
                    if history and prefix.startswith("Weapon"):
                        entry["role"] = "unclassified"
                    elif history:
                        entry["role"] = "history-page"
                    elif prefix.startswith("Weapon"):
                        entry["role"] = "legacy-import" if path.parent.name == "SaveGames" else "legacy-fixture"
                    else:
                        entry["role"] = "campaign-bank" if path.parent.name == "SaveGames" else "campaign-fixture"
                if len(header) == 8 and header[:4] == b"GSAV":
                    entry.update(format="GSAV", schema=int.from_bytes(header[4:], "little"))
                else:
                    entry["format"] = {b"GSH1": "GSH1", b"GVAS": "GVAS"}.get(header[:4], "unknown")
            except OSError as error:
                entry["error"] = str(error)

    entries.sort(key=lambda entry: entry["path"].casefold())
    return {
        "root": str(root),
        "status": "partial" if issues or any("error" in entry for entry in entries) else "scanned",
        "issues": issues,
        "counts": dict(Counter(entry["role"] for entry in entries)),
        "entries": entries,
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("roots", type=Path, nargs="+")
    args = parser.parse_args()
    print(json.dumps([inventory(root.absolute()) for root in args.roots], indent=2))
