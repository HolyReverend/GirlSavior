# Route selection and admission

Work in [Expeditions/Rooms](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/). In GirlSaviorRuntimeExpeditionChallengeRules.cpp expose one shared rule for the required counts. Use the resolved physical size from the card on planning and count unique physical rooms on admission. Include both legs and all spurs once. Exclude Camp passage sections. Check that the selected size survives retries.

## Build the plan

- In GirlSaviorMissionRouteGenerator.cpp replace GetHuntBlockingVariantOrder with catalog eligibility by role, tier I, template, region, orientation and usable anchors. Remove the mission ID, three-spur cutoff and base-quota veto. Below 30 try only a gate-free plan. From 30 shuffle compatible Key and Door families equally with a deterministic stream, try the other on failure and never append a gate-free option. Preserve the Door request draw.
- In MakeTableRecipe budget the gate before spending free rooms. Place it after early extraction on a common segment. For a fork use a shared room before the split or after the merge. Preserve both leg connections and the quiet approach. Protect the required weapon encounter and find, the second Recon landmark, the required shared cache, the rescue arena and the Hunt target as appropriate. Confirm actual completion conditions for each resource replay and put the gate before any route can complete them.
- Feed all eligible terminal families to TryAssignRuntimeExpeditionSideContent independently of the gate. Remove the Plates predicate and exclusion. Preserve the guaranteed endpoint, paired combat draws, elite and mini-boss budgets, unique families and distinct deterministic draws. A transit puzzle cannot satisfy the terminal minimum. Use the existing quota uplift for gate plus terminal count before optional draws. For 36 rooms with three terminal puzzles reserve four puzzle rooms in total.
- Keep spacing, combat majority and all trap checks from Steps 64–68. Follow the [eligibility lessons](../Lessons/PresentationAndSelection.md#discrete-thresholds-and-room-eligibility). Retry compatible modules and placements before reducing optional content. Keep mandatory roles even in the combat reserve. If no approved same-size plan fits, report the failed requirement through existing launch diagnostics and leave Camp and the previous save intact.

## Reject invalid graphs

In GirlSaviorRuntimeExpeditionAdmission.cpp replace the gate-versus-Plates check with independent counts of unique gate rooms, gate connections and actual terminal side rooms. Check physical links and milestone reachability with side rooms omitted. With the puzzle shut, the action and early exit remain reachable and mission completion is impossible. Open only that gate and verify the mission can proceed while preserving its own final lock. Reject a bypass on either leg, an unreachable action, a second gate, an isolated terminal or an optional challenge counted twice. Apply the new rules to fresh plans. See [saved compatibility](Integration.md).

## Required skills

Use `level-design` for common paths and retreat, `girlsavior-expedition-pacing` for workload and `girlsavior-expedition-content-validation` for graph fixtures.
