"""Write the Step 62 case reconciliation from a full Unreal Automation report."""
import argparse
from collections import Counter
import csv
import json
from pathlib import Path
import re
import subprocess
import sys

INVENTORY = Path(__file__).resolve().parent
REPO = INVENTORY.parents[3]
COMPLEX = "GirlSavior.ExpeditionRuntimeGeneration.TableReturnRooms"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("index", type=Path)
    parser.add_argument("output", type=Path, help="New CSV under Saved/Step62Evidence")
    args = parser.parse_args()
    evidence = REPO / "GirlSavior/Saved/Step62Evidence"
    if not args.output.resolve().is_relative_to(evidence.resolve()):
        parser.error("Output must be under GirlSavior/Saved/Step62Evidence.")

    comparison = subprocess.run(
        [sys.executable, str(INVENTORY / "CompareAutomation.py"), str(args.index), "--roster"],
        check=False,
    )
    baseline = {}
    for line_number, line in enumerate(
        (INVENTORY / "Automation.md").read_text(encoding="utf-8-sig").splitlines(), 1
    ):
        if line.startswith("| `GirlSavior."):
            name, _, _, assertions, disposition, owner, successor = line.strip("|").split(" | ")
            baseline[name.strip().strip("`")] = (line_number, assertions, disposition, owner, successor.strip())

    declarations = {}
    ambiguous = set()
    for source in (REPO / "GirlSavior/Source/GirlSavior").rglob("*.cpp"):
        contents = source.read_text(encoding="utf-8-sig", errors="replace")
        for declaration in re.finditer(
            r'IMPLEMENT_\w*AUTOMATION_TEST\s*\(\s*(\w+)\s*,\s*"(GirlSavior\.[^"]+)"',
            contents,
        ):
            test_class, name = declaration.groups()
            body = re.search(rf"\b{test_class}::RunTest\s*\(", contents)
            source_line = contents.count("\n", 0, declaration.start()) + 1
            body_line = contents.count("\n", 0, body.start()) + 1 if body else source_line
            path = source.relative_to(REPO).as_posix()
            if name in declarations:
                ambiguous.add(name)
            declarations[name] = (f"{path}#L{source_line}", f"{path}#L{body_line}")

    report = json.loads(args.index.read_text(encoding="utf-8-sig"))
    project_tests = [test for test in report["tests"] if test["fullTestPath"].startswith("GirlSavior.")]
    rows = []
    issues = []
    covered = Counter()
    for test in project_tests:
        leaf = test["fullTestPath"]
        base = COMPLEX if leaf.startswith(COMPLEX + ".") else leaf
        declaration, assertion_body = declarations.get(base, ("", ""))
        if not declaration or base in ambiguous:
            issues.append(f"{leaf}: missing or ambiguous declaration")
        baseline_line, assertions, disposition, owner, successor = baseline.get(
            base, (0, "", "Added", "", "Current RunTest body")
        )
        cohort = "Step 54 baseline" if baseline_line else "Post-baseline addition"
        covered[cohort] += 1
        warnings, errors = test["warnings"], test["errors"]
        outcome = test["state"]
        if outcome == "Success" and warnings:
            outcome = "SuccessWithWarnings"
        if errors:
            issues.append(f"{leaf}: {errors} reported errors")
        rows.append({
            "leaf": leaf,
            "declaration_name": base,
            "cohort": cohort,
            "baseline_evidence": f"Automation.md#L{baseline_line}" if baseline_line else "",
            "baseline_assertion_labels": assertions,
            "disposition": disposition,
            "first_owner": owner,
            "coverage_successor": successor,
            "current_declaration": declaration,
            "current_assertion_body": assertion_body,
            "report": args.index.resolve().as_posix(),
            "runtime_state": test["state"],
            "outcome": outcome,
            "warnings": warnings,
            "errors": errors,
        })
    if len(baseline) != 270 or covered != {"Step 54 baseline": 278, "Post-baseline addition": 33}:
        issues.append(f"Expected 270 baseline declarations, 278 legacy leaves and 33 additions. Got {len(baseline)}, {dict(covered)}.")

    for issue in issues:
        print(issue, file=sys.stderr)
    if comparison.returncode or issues:
        return 1

    with args.output.open("x", encoding="utf-8-sig", newline="") as output:
        writer = csv.DictWriter(output, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(sorted(rows, key=lambda row: row["leaf"]))
    print(f"{dict(covered)}. Outcomes {dict(Counter(row['outcome'] for row in rows))}.")
    print(f"Warning entries reported by cases: {sum(row['warnings'] for row in rows)}.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
