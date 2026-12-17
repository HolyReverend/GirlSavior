"""Compare the Step 54A ledger leaves with an Unreal Automation index.json."""
import argparse
import collections
import json
from pathlib import Path
import re


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("index", type=Path, help="Unreal Automation report index.json")
    parser.add_argument("--passage", action="store_true", help="Include the new 54A crossing test")
    parser.add_argument("--epoch", action="store_true", help="Include both new Step 54 cases")
    parser.add_argument("--visits", action="store_true", help="Include Steps 54 and 55")
    parser.add_argument("--world", action="store_true", help="Include Steps 54 through 56")
    parser.add_argument("--live", action="store_true", help="Include Steps 54 through 57")
    parser.add_argument("--suspension", action="store_true", help="Include Steps 54 through 58")
    parser.add_argument("--bends", action="store_true", help="Include the Step 58 manual-review corrections")
    parser.add_argument("--terminal", action="store_true", help="Include Step 59 terminal results")
    parser.add_argument("--roster", action="store_true", help="Include Step 60 roster and ownership cases")
    args = parser.parse_args()
    if args.roster:
        args.terminal = True
    if args.terminal:
        args.bends = True
    if args.bends:
        args.suspension = True
    if args.suspension:
        args.live = True
    if args.live:
        args.world = True
    if args.world:
        args.visits = True
    inventory = Path(__file__).parent

    complex_base = "GirlSavior.ExpeditionRuntimeGeneration.TableReturnRooms"
    declarations = re.findall(
        r"^\| `(GirlSavior\.[^`]+)` \|",
        (inventory / "Automation.md").read_text(encoding="utf-8-sig"),
        re.MULTILINE,
    )
    generated = re.findall(
        r"^\| ((?:Rescue|Reconnaissance|ResourceGathering|Hunt|WeaponSearch)\.\S+) \|",
        (inventory / "README.md").read_text(encoding="utf-8-sig"),
        re.MULTILINE,
    )
    if declarations.count(complex_base) != 1 or len(generated) != 9:
        parser.error("Expected one complex declaration with nine generated leaves.")
    expected = collections.Counter(
        [name for name in declarations if name != complex_base]
        + [f"{complex_base}.{suffix}" for suffix in generated]
    )
    report = json.loads(args.index.read_text(encoding="utf-8-sig"))
    if args.passage or args.epoch or args.visits:
        expected["GirlSavior.Expeditions.Passage.TrailingCapsule"] += 1
    if args.epoch or args.visits:
        expected["GirlSavior.Save.Campaign.EpochIsolation"] += 1
    if args.visits:
        expected["GirlSavior.Campaign.Visits.Capacity"] += 1
        for case in ("EarlyGateway", "ReceiptArchive", "RouteDigest", "RouteFrame"):
            expected[f"GirlSavior.Save.Visits.{case}"] += 1
        for case in ("BankFaults", "Equipment", "PayloadRecovery", "Progression", "StoryAndRollback", "Terminal", "Transactions"):
            expected[f"GirlSavior.Save.Campaign.Visits.{case}"] += 1
    if args.world:
        expected["GirlSavior.Expeditions.PassageArt.Geometry"] += 1
        for case in ("Admission", "CardPreference", "PreparationPersistence", "Thresholds"):
            expected[f"GirlSavior.Seamless.{case}"] += 1
    if args.live:
        expected["GirlSavior.Seamless.ProjectedPlan"] += 1
        for case in ("TerminalDraws", "TerminalFit"):
            expected[f"GirlSavior.ExpeditionRuntimeGeneration.PassageDistribution.{case}"] += 1
    if args.suspension:
        expected["GirlSavior.Save.Campaign.Visits.SideStateContinuity"] += 1
    if args.bends:
        expected["GirlSavior.Seamless.CampOrientation"] += 1
    if args.terminal:
        expected["GirlSavior.Camp.Results.TerminalVisit"] += 1
        for case in ("TerminalWeaponDelivery", "TerminalVerifiedRescueDeath"):
            expected[f"GirlSavior.Save.Campaign.Visits.{case}"] += 1
    if args.roster:
        for case in ("Seamless.EntranceRoster", "Expedition.Loot.FinalReward", "Expeditions.HallArt.Geometry", "Save.Campaign.Visits.PartialRescue", "Save.Campaign.Visits.RequestReservation", "Save.Campaign.Visits.RingDeposit"):
            expected[f"GirlSavior.{case}"] += 1
    project_tests = [
        test for test in report["tests"] if test["fullTestPath"].startswith("GirlSavior.")
    ]
    discovered = collections.Counter(test["fullTestPath"] for test in project_tests)
    missing = expected - discovered
    unexpected = discovered - expected
    duplicate_paths = [name for name, count in discovered.items() if count > 1]
    states = collections.Counter(test["state"] for test in project_tests)
    unfinished = [test["fullTestPath"] for test in project_tests if test["state"] != "Success"]
    print(f"Source leaves {expected.total()}. Runtime leaves {discovered.total()}.")
    print(f"Runtime states {dict(states)}.")
    for label, paths in (
        ("Source only", missing),
        ("Runtime only", unexpected),
        ("Duplicate runtime paths", duplicate_paths),
        ("Tests without Success", unfinished),
    ):
        print(f"{label} ({len(paths)}): {', '.join(sorted(paths)) or 'none'}")
    return int(bool(missing or unexpected or duplicate_paths or unfinished))


if __name__ == "__main__":
    raise SystemExit(main())
