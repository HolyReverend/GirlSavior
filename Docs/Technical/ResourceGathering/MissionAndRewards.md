# 18A · Mission definition, cache claims and awards

[Step 18 plan](ImplementationPlan.md) · [Data authoring and map binding](RouteAndPresentation.md) · [Commit and restore](Persistence.md)

## Mission contract

Paths in the table are relative to [GirlSavior/Source/GirlSavior](../../../GirlSavior/Source/GirlSavior/).

| Owner | Proposed change |
| --- | --- |
| `Expeditions/GirlSaviorExpeditionDefinition.h/.cpp` | Append `ResourceGathering` to `EGirlSaviorExpeditionMode` and `FixedTwoBranchResourceGathering` to `EGirlSaviorExpeditionRouteTopology`. Add `FGirlSaviorResourceGatheringSpec` to the Data Asset and to `FGirlSaviorExpeditionSpec`. It supplies `FName ObjectiveId`, `FName EarlyTargetCacheId`, `FName SharedTargetCacheId` and `TArray<FGirlSaviorMaterialAward> ObjectiveAwards`. Copy in `MakeSpec` and canonicalize awards by material ID as for Hunt. Add `bool ValidateResourceGathering(FText& OutError) const` to the spec. |
| `Expeditions/GirlSaviorExpeditionSessionSubsystem.cpp`, `Camp/GirlSaviorCampDefinition.cpp` | Include the new mode in definition resolution, launch validation and trusted mission readmission. Continue to require confirmed campaign and loadout. Resource Gathering is available from the starter Camp, including with zero rescued heroines and empty support slots. Each departure gets a fresh `RunId`. The existing weapon replay selection path still uses `CanReplayForResources` for Weapon Search. |
| `Expeditions/GirlSaviorExpeditionRoute.h/.cpp`, `GirlSaviorExpeditionRouteCheckpoint.cpp` | Bind the admitted objective and resolved actors. Route `TryInteract` through normal cache interaction for early supplies and the optional final chest. For the shared target, check the first claim and stage a completion candidate. 18C queues and publishes the candidate and extends `DescribeObjective` for persistence. `IsObjectiveComplete`, availability and prompts project the accepted claim state. Placed enemies supply pressure and combat loot. The gathering objective alone owns the final gate, and the other joins are open arches. |
| `Expeditions/Loot/GirlSaviorExpeditionLootComponent.*`, `GirlSaviorExpeditionLootTypes.h` | Register the trusted target IDs, objective award batch and final gate requirement in `FGirlSaviorRunLootInit`. Reuse cache resolution and the bag's checked material addition. Make `TryOpenCache` reject the shared target and an objective-gated final cache while incomplete. Add `bool TryStageResourceGatheringCompletion(FName SharedCacheId, FGirlSaviorRunLootSnapshot& OutSnapshot, FText& OutError) const` as the shared target's claim path. It validates the run and both target IDs, combines the shared cache and objective awards with checked quantities, and stages the opened cache and the applied objective marker. It publishes only through [the checkpoint boundary](Persistence.md#completion-boundary). |

Validate the new mode with known distinct stable IDs, its matching topology, a valid mission profile and positive, unique award rows present in the profile's material table. Fields specific to other types stay empty. Reject a missing target, target identity reused by an optional cache or exit, incompatible award group, and an objective override in an unrelated mode. The saved route check owns actor placement, final cache identity and actual reachability. [Data-validation routing](../../../Codex/UnrealSkills.md#content-assets)

## Reward contract

The saved pilot uses `DA_CombatLoot_Weapon`. Exercise `DA_CombatLoot_Support` in native fixtures with the values below. Use `/Game/Data/DataTables/DT_UpgradeMaterials` for IDs, labels, icons and groups. `UGirlSaviorCombatLootProfile` identifies the ordinary drop and the enemy cadence. The cache definitions and mission's `ObjectiveAwards` identify the special materials explicitly. Early and final resources enter the bag. The warehouse changes through terminal settlement. [Loot data](../ExpeditionLoot/Stage01-CombatMaterials.md) · [Game design quantities](../../GameDesign/Mechanics/Progression/UpgradeLoot.md#сундуки-и-награды-за-цели)

| Source | Weapon pilot | Support fixture |
| --- | --- | --- |
| Early target by early exit | 2 `TwilightAlloyShard` + 4 `BuildingMaterials` | 2 `EchoThread` + 4 `BuildingMaterials` |
| Shared target after the branches merge | 4 `TwilightAlloyShard` + 1 `HardenedCore` | 4 `EchoThread` + 1 `ResonancePrism` |
| Posted objective award on successful shared claim | 1 `HardenedCore` + 6 `BuildingMaterials` + 1 `MountingAssembly` | 1 `ResonancePrism` + 6 `BuildingMaterials` + 1 `MountingAssembly` |
| Optional final cache past the gate | 4 `TwilightAlloyShard` + 1 `HardenedCore` + 1 random unique | 4 `EchoThread` + 1 `ResonancePrism` + 1 random unique |

- Enemy drops use the selected profile, including the existing cap of three ordinary materials per room. Test exact chest/goal counts with no kill credits, then test enemy awards separately. A full pilot run with all three caches and zero other loot carries 10 shards, 3 cores, 10 building materials, 1 mounting assembly and 1 unique. A completed run that skips the final chest carries 6 shards, 2 cores, 10 building materials and 1 mounting assembly before combat drops.
- Reuse the nine eligible unique IDs in `DA_LootCache_Final`. Resolve one uniform choice at launch through the existing cache path, including items for locked weapons or heroines. A resume restores that choice. A fresh run resolves its own draw and may legitimately pick the same item. [Final chest rules](../../GameDesign/Mechanics/Progression/UpgradeLoot.md#уникальная-награда-финального-сундука)
- At `0/2` only the early target can advance the goal. After its claim, progress is `1/2`, with the final path closed. On verified shared target completion, project `2/2`, award the posted bonus and the run's `ExperiencePerObjective` once, then enable the shared gate, final chest and final exit. The current starting objective award is 30 XP. The first and final cache have zero objective XP. [XP rules](../../GameDesign/Mechanics/Progression/HeroProgression.md#уровень-героя)

## Implementation checks

- [x] Verify valid definitions and reject invalid identity and profile cases. Exercise a fresh campaign with empty support and rerun the Weapon Search replay check.
- [x] Exercise early, repeated, out-of-order and unrelated cache claims. Project a staged shared claim to check `0 → 1 → 2`, the exact posted bonus, the optional final chest and a fresh run reset. Run both material profiles and verify an overflowing shared claim leaves the bag and opened flags intact.
- [x] Run the focused Automation cases for Resource Gathering, expedition loot, Weapon Search replay and fixed rescue. [18A evidence](Acceptance.md#18a-execution-record)

18C verifies live objective XP and checkpoint publication together. Its tests use the shared claim after the native candidate is ready. [Persistence cases](Persistence.md#implementation-checks)

## Required skills

- `ue-cpp-foundations` and `ue-data-assets-tables` for the reflected definition, material rows and asset validation. Use Russian editor-facing comments for editable Data Asset properties. [Implementation rules](../ImplementationRules.md#comments)
- `ue-gameplay-framework` for confirmed launch ownership, `ue-testing-debugging` for the native fixtures and `ue-run-tests` for the regression filters.
