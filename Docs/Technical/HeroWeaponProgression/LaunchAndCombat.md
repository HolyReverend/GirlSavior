# Permanent build and generated launch budget

Native paths are relative to `GirlSavior/Source/GirlSavior/`. The managed launch freezes the verified campaign's build. New generated layouts use the existing Step 14 calculation. [16D verification](Acceptance.md#16d-execution-record)

## 16D · Freeze and apply purchased stats

- [x] In `UGirlSaviorExpeditionSessionSubsystem::RequestLaunch`, read the verified progression for the campaign that owns the confirmed loadout. Refuse an unreadable or mismatched profile through the Table recovery flow. `FGirlSaviorResolvedPermanentBuild` freezes starting banked XP, the XP rules and the maximum-health multiplier in `FGirlSaviorExpeditionLaunch`.
- [x] Apply Pistol Damage I by weapon ID to the validated copied `FGirlSaviorResolvedWeaponSlot::Row` before launch. The firearm uses that row for the projectile's damage. The other slots, shared authored table and the fire component's next-shot deadline retain their existing behavior. [Weapon values and actual projectile](../Weapons/WeaponDataAndCombat.md) · [Weapon handoff](../Weapons/WeaponLoadout.md)
- [x] Configure the resolved weapon slots and permanent health cap before restoring cards, attaching support and publishing the bound pawn. The damage receiver calculates the permanent maximum from the authored base. A fresh pawn starts at its resolved max. Rebinding preserves current health. A replacement receives the previous pawn's current health, bounded by its own resolved max. Barrier state follows the existing pawn and support rules.
- [x] Use the authored health base for card increments and the permanent maximum for the starting cap. At a 100-health base, Fortress adds 3 on top of Health I for a cap of 108. Clearing the cards restores the 105 cap and clamps health as needed. [Card composition](../ExpeditionUpgrades/CardEffects.md)
- [x] Verify actual 20 → 21 projectile damage with a controlled copy of the Pistol row, and separately verify the authored 10 → 10.5 launch values. The checks cover range, cadence, a Pistol outside slot 1, rebind and replacement, Fortress and a rank-zero launch after returning from the purchased run. [16D verification](Acceptance.md#16d-execution-record)

## 16D · Feed committed values to the selector

- [x] Capture selector inputs from the same verified campaign. Count banked XP, saved roster identities, purchased passives and all purchased lines on owned weapons in the fixed reference catalog, regardless of current equipment. Support ranks contribute zero. Use the existing exact-unit budget formula. [Budget inputs and formula](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/BudgetAndSelection.md#progress-and-profiles)
- [x] Use those inputs for fresh generated requests. The Step 15 override remains explicit in Development fixtures. Normal authored variants retain their saved layouts and use the new combat build.
- [x] With `-GirlSaviorExpeditionReplay=<RunId>`, use recorded progress, budget, roles, waves, puzzles, loot and package identities. Use current equipment and verified progression for the playable build and starting XP. Step 17 owns active-run continuation. [Replay contract](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/LaunchAndReplay.md#resolved-layout-record)
- [x] Verify the rank contributions of 5/360 for Pistol I and 3/360 for Health I. In the Rescue profile these add about 0.009722 and 0.005833 to the budget. The tests cover a threshold where a rounded wave target rises and a same-seed case with the same wave settings. The pre-purchase record reproduces after purchase and is rejected if the catalog differs. [16D verification](Acceptance.md#16d-execution-record)

## Required skills

- `ue-cpp-foundations` and `ue-actor-component-architecture` for the frozen launch and pawn binding.
- `girlsavior-combat-design` for stat composition and the controlled damage checks.
- `girlsavior-expedition-world-assembly` and `girlsavior-expedition-content-validation` for generated records, authored controls and saved asset admission.
- `ue-testing-debugging`, `ue-run-tests` and `ue-pie-python` for combat and launch verification.
