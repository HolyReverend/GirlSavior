# Combat tuning playtests

Isolated Development protocols for two proposals from the [combat audit](../../GameDesign/CombatDesignUEDelta.md). These comparisons have their own results and decisions, outside [Step 7 acceptance](Acceptance.md).

## Required skills

Use `girlsavior-combat-design` for the shared firing deadline and tuning comparisons, `ue-testing-debugging` and `ue-run-tests` for timed assertions, and `ue-pie-python` to capture actual strikes, inputs and warning overlap.

## Ida turret timing

9A ran the comparison with an isolated candidate in Development Editor. The ordinary game keeps the current catch-up schedule for the mixed run. Candidate adoption is pending. [9A evidence](../MixedCombatSupport/OffensiveAbilities.md#9a-execution-record--2026-12-01) · [Decision](../../OpenItems/GS-018-HeroineSupportPlaytest.md#тайминг-турели-в-9а--2026-12-01)

**Owners** — `Support/GirlSaviorSupportActiveEffects.cpp`, `Tests/HeroineSupportCombatTests.cpp` and the existing support fixture. [Current implementation rules](../HeroineSupport/Abilities.md#ida) · [Proposed behavior](../../GameDesign/Mechanics/Heroines/Ida/RuneTurret.md#задержка-кадра)

- [ ] Record the current `GirlSavior.Support.OffensiveActives` result. With a turret placed at game time 0 and an eligible 100-HP target, advancing once at 2.2 s processes two 6-damage checks. Capture shot indices and timestamps as the baseline.
- [ ] In an isolated candidate build, modify the turret branch of `UGirlSaviorActiveSupportRuntime::Advance`. Compute the most recent due index from elapsed game time and the authored interval. If it is at least `Count + 1`, end the turret without a strike. Otherwise consume the latest due index when it is at least `NextShot`, and advance `NextShot` past it before dispatching the strike. Earlier checks are skipped. Reuse `Strike` for fresh target selection. A miss consumes its check. End after the final check. Preserve room, dispatch and run-close checks and the cooldown set at placement.
- [ ] Compare steady updates at 1, 2, 3 and 4 s, a single advance at 2.2 s, a repeat at the same time, and a jump to exactly 5.0 s. Expect four normal opportunities, only the slot-2 strike at 2.2 s with 94 HP remaining, no duplicate, and no new strike at 5.0 s. An advance in the fourth slot before 5.0 s can consume its check once. Verify room departure, pause, a missing target, and an end during damage dispatch. Readiness stays at 12 s from placement.
- [ ] Run the focused support suite and one real combat comparison with an artificial delay in the fixture. Log scheduled indices, actual strikes, cooldown and cleanup. Decide whether fewer simultaneous strikes justify losing overdue opportunities. Record the result in [GS-018](../../OpenItems/GS-018-HeroineSupportPlaytest.md). If the candidate is adopted, update the default contract and the existing automated expectation in the same change.

## Shotgun burst and shared deadline

**Owners** — `DT_Weapons`, `Combat/GirlSaviorFireComponent.*` and `Tests/WeaponCombatTests.cpp`. [Weapon tuning](../Weapons/WeaponDataAndCombat.md) · [Design comparison](../../GameDesign/Mechanics/Weapons/Weapons.md#сравнение-урона)

On December 4 the player chose to keep the 0.70 s interval. The 16E control measured both intervals on a single target, on a group and after a switch to the pistol. Permanent build balance and the broader live weapon checks remain open. [16E result and decision](../HeroWeaponProgression/Acceptance.md#permanent-power-control) · [GS-016](../../OpenItems/GS-016-HeroProgressionPlaytest.md) · [GS-017](../../OpenItems/GS-017-WeaponPlaytest.md)

### Original comparison protocol

- [ ] Use the current weapon playtest route and a disposable profile. The existing `-GirlSaviorWeaponCombatTest` flag selects the default test loadout. Add a test-only candidate override on a fresh `FGirlSaviorResolvedWeaponSlot` copy before `ConfigureExpeditionWeapons` and before any shot. Set only the copy’s shotgun `ShotsPerSecond` to `1 / 2.26`. Compare with `1 / 0.70` at identical settings. Keep five pellets, damage 20, fan step 6°, full damage to 300 cm, then falloff to zero at 800 cm. Record the resolved cadence for both runs from the same map and player position. [Existing loadout fixture](../Weapons/ImplementationPlan.md#w2-fixture)
- [ ] In `GirlSavior.Weapons.Combat.SwitchSchedule`, add the candidate 2.26 s deadline and the following 0.25 s pistol interval to the schedule assertions. In rendered PIE, fire the shotgun, switch before its deadline, try holding fire from before the switch, then issue a fresh press before readiness. Confirm switching clears old input, a fresh held press can fire at the first eligible tick, and a press released entirely before readiness is discarded. The first pistol shot respects the committed shotgun deadline and starts its next interval on actual discharge. Re-run `GirlSavior.Weapons.Combat.ShotgunFan` and `GirlSavior.Weapons.Combat.DamageFalloff`.
- [ ] Compare time to first kill, time to clear and damage taken in a close single-target fight, a close group fight and a middle-distance fight. Include a far Shooter for the pistol baseline and a shotgun-to-pistol switch after the opening blast. Log actual shot times. Compare rank-0 weapons without support or cards first, then repeat the close fight with Saira. Use the same movement paths and enemy setups in both variants.
- [ ] Record the full-rank estimate separately from runtime evidence. The original control assumed five hits, ×1.15 damage and ×1.10 rate, giving `100 × 1.15 × 1.10 / 2.26 ≈ 55.97 damage/s`. The rank-0 playtest checks the shotgun's close-range role. Step 16 owns the purchased-rank check. [Design comparison](../../GameDesign/Mechanics/Weapons/Weapons.md#сравнение-урона)
