"""Join finite and rescue 9D rows to their same-weapon empty controls."""

import argparse
import csv
import json
import math
from collections import Counter
from pathlib import Path


RESCUE_CHARGE_PROFILES = {"DA_WaveProfile_RescueActive", "DA_WaveProfile_RescueFixedActive"}


def load_runs(path):
    runs = json.loads(path.read_text(encoding="utf-8"))
    assert runs["complete"] and not runs["issues"] and len(runs["rows"]) == 21, str(path)
    by_selection = {}
    for row in runs["rows"]:
        request = row["requested"]
        selection = request["weapon"], *request["slots"]
        resolved_slots = row["slots"] if "slots" in row else [row["slot1"], row["slot2"]]
        assert [row["weapon"], *resolved_slots] == list(selection), row
        assert selection not in by_selection, selection
        by_selection[selection] = row
    assert len({row["runId"] for row in by_selection.values()}) == 21, str(path)
    return by_selection


def eligible(finite, rescue):
    if not finite["valid"]:
        return finite["reason"]
    if finite["outcome"] not in ("cleared", "defeated", "timeout"):
        return finite["outcome"]
    if rescue["outcome"] not in ("charged", "defeated", "timeout"):
        return rescue["outcome"]
    return ""


def starts_match(fight, rescue, control_fight, control_rescue):
    static_enemy = ("role", "authoredPosition", "authoredRotation", "authoredScale", "authoredHP", "startHP", "attackTickEnabled")
    quiet_enemy = ("role", "room", "profile", "hp", "attacks")
    def lineup(row, fields):
        return sorted(tuple(enemy[key] for key in fields) for enemy in row["roster"])
    return (len(fight["roster"]) == 3 and lineup(fight, static_enemy) == lineup(control_fight, static_enemy)
            and all(abs(a["startDistanceCm"] - b["startDistanceCm"]) <= 15
                    for a, b in zip(fight["roster"], control_fight["roster"]))
            and fight["startHealth"] == control_fight["startHealth"] == rescue["startedHealth"]
            and fight["startBaseBarrier"] == control_fight["startBaseBarrier"] == rescue["baseBarrier"]
            and fight["torchRadius"] == control_fight["torchRadius"] == 950
            and fight["weaponSeed"] == control_fight["weaponSeed"] == rescue["seed"]
            and lineup(rescue, quiet_enemy) == lineup(control_rescue, quiet_enemy)
            and rescue["startedHealth"] == control_rescue["startedHealth"]
            and rescue["activationHealth"] == control_rescue["activationHealth"]
            and rescue["activationBaseBarrier"] == control_rescue["activationBaseBarrier"]
            and rescue["seed"] == control_rescue["seed"]
            and rescue["chargedProfile"] == control_rescue["chargedProfile"]
            and rescue["chargedProfile"] in RESCUE_CHARGE_PROFILES
            and math.dist(rescue["activationPosition"], control_rescue["activationPosition"]) <= 25)


def compare(finite_rows, rescue_rows):
    for selection, finite in finite_rows.items():
        weapon, first, second = selection
        rescue = rescue_rows[selection]
        control = (weapon, "None", "None")
        control_finite, control_rescue = finite_rows[control], rescue_rows[control]
        issue = eligible(finite, rescue) or eligible(control_finite, control_rescue)
        if not issue and not starts_match(finite, rescue, control_finite, control_rescue):
            issue = "starting setup differs from same-weapon control"
        clear = finite["gameSeconds"] if finite["outcome"] == "cleared" else None
        clear_delta = clear - control_finite["gameSeconds"] if not issue and clear is not None and control_finite["outcome"] == "cleared" else None
        charge_time_delta = (rescue["elapsed"] - control_rescue["elapsed"]
                             if not issue and rescue["outcome"] == control_rescue["outcome"] == "charged" else None)
        yield dict(weapon=weapon, slot1=first, slot2=second, finiteRun=finite["runId"], rescueRun=rescue["runId"],
                   comparable=not issue, issue=issue, finiteOutcome=finite["outcome"], clearSeconds=clear,
                   clearDelta=clear_delta, finiteHealthLost=finite["healthLost"], finiteBarrierLost=finite["barrierLost"],
                   finiteTotalLost=finite["healthLost"] + finite["barrierLost"],
                   finiteHealthLostDelta=None if issue else finite["healthLost"] - control_finite["healthLost"],
                   finiteBarrierLostDelta=None if issue else finite["barrierLost"] - control_finite["barrierLost"],
                   finiteHits=finite["hits"], finiteSurvivors="|".join(finite["survivors"]),
                   rescueOutcome=rescue["outcome"], rescueTrialSeconds=rescue["elapsed"], rescueCharge=rescue["charge"],
                   chargeTimeDelta=charge_time_delta,
                   first20Charge=rescue["first20Charge"], first20Outside=rescue["first20Outside"],
                   first20ChargeDelta=None if issue else rescue["first20Charge"] - control_rescue["first20Charge"],
                   outside=rescue["outside"], exits=rescue["exits"], forcedExits=rescue["forcedExits"],
                   rescueHealthLost=rescue["healthLost"], rescueBarrierLost=rescue["barrierLost"],
                   rescueHealthLostDelta=None if issue else rescue["healthLost"] - control_rescue["healthLost"],
                   rescueBarrierLostDelta=None if issue else rescue["barrierLost"] - control_rescue["barrierLost"],
                   rescueTotalLost=rescue["totalLost"], rescueHits=rescue["hits"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("finite", type=Path)
    parser.add_argument("rescue", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    finite, rescue = load_runs(args.finite), load_runs(args.rescue)
    assert finite.keys() == rescue.keys(), "Matrix selections differ"
    rows = list(compare(finite, rescue))
    args.output.mkdir(parents=True, exist_ok=True)
    with (args.output / "Comparison.csv").open("w", encoding="utf-8", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    summary = {"comparable": sum(row["comparable"] for row in rows), "rows": len(rows),
               "finiteOutcomes": Counter(row["finiteOutcome"] for row in rows),
               "rescueOutcomes": Counter(row["rescueOutcome"] for row in rows),
               "issues": [row for row in rows if not row["comparable"]]}
    (args.output / "ComparisonSummary.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
    return 0 if not summary["issues"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
