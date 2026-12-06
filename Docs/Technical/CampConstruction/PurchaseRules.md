# Camp construction purchase rules

[Implementation plan](ImplementationPlan.md) · [Construction design](../../GameDesign/Mechanics/Camp/ShelterDevelopment.md#первый-выбор)

## Offers and saved facts

| Offer | Initial → purchased level | Rescue prerequisite | Cost | Immediate effect |
| --- | --- | --- | --- | --- |
| Expedition Table II | 1 → 2 | Liora belongs to the committed rescued roster | 6 `BuildingMaterials` and 1 `MountingAssembly` | Table II presentation and satisfied construction prerequisite for Reconnaissance |
| Living Shelter I | 0 → 1 | At least one Camp-roster heroine belongs to the committed rescued roster | 6 `BuildingMaterials` | The shelter is built and its site is available for future personal scenes that meet their own conditions |

Use the committed `FGirlSaviorCampaignState::RescuedHeroineIds`. Normal evacuation records this saved fact with its receipt. A genuine v3 profile can have the saved heroine without a modern receipt, and the rescue card treats that heroine as already rescued. This proposal also recognizes deliberate persistent Development roster grants. Transient support overrides, selected support and unrelated heroine IDs supply no prerequisite. Bind the shelter check to IDs in the authored Camp roster and Table II to the stable ID `Liora`. [Rescue storage and migration](../HeroineRescue/PersistenceAndLoot.md) · [Development roster grant](../Cheats.md)

Use Camp `Warehouse` counts. A missing key means zero. Display price, stock and either the missing quantity `max(0, price - stock)` or the available remainder for each charged material `stock - price`. Recompute the entire view from the same verified snapshot after a relevant save, returning from an expedition or reopening the tab. Construction draws from no other material group. Use display names and icons from the shared material table.

## Ownership and interfaces

Paths in the table are relative to `GirlSavior/Source/GirlSavior/` unless prefixed with `/Game/`.

| File or asset | Responsibility |
| --- | --- |
| `Camp/GirlSaviorCampConstruction.h/.cpp` | Define the two native offers in stable Table-then-Shelter order, `EGirlSaviorCampBuilding` values `ExpeditionTable` and `LivingShelter`, `FGirlSaviorCampBuildingLevels`, and the pure rules for eligibility and wallet projection. |
| `Camp/GirlSaviorCampDefinition.h/.cpp` | Expose `ConstructionMaterialTable`. Validate that both fixed IDs resolve to `FGirlSaviorMaterialRow` rows in the `Construction` group with readable display names. Limit runtime catalog failures to Buildings so existing mission fixtures and routes can run. |
| `/Game/Data/DataAssets/Camp/DA_CampPrototype` | Assign `/Game/Data/DataTables/DT_UpgradeMaterials` to the new reference. Maintain prices in the two native offers, with the first-pass design costs above. |
| `Save/GirlSaviorCampaignSaveSubsystem.h/.cpp` | Expose `HasExpeditionTableLevelTwo(FGuid ExpectedCampaignId) const -> bool`. Return true only for the matching ready, committed campaign with Table level 2. Expedition launch in step 20 can combine this prerequisite with its own gates. |

The shared evaluator `EvaluateCampConstructionOffer(const FGirlSaviorCampaignState& State, const UGirlSaviorCampDefinition& Camp, EGirlSaviorCampBuilding Building) -> FGirlSaviorCampConstructionOfferView` supplies the offered transition, ordered `FGirlSaviorMaterialAward` cost, counts, blockers and next action to both query and commit paths. Include explicit states for unavailable offer, rescue required, unaffordable, available and built. Campaign readiness and unresolved writes belong to the save/controller boundary. The controller adds localized display text and the world view uses the saved levels only.

The next action before rescue points to the rescue mission. When rescue is satisfied and stock is short, point to repeatable «Сбор ресурсов». Use the existing mission-selection action for that shortcut where present. After a purchase, update the remaining offer. For Table II, communicate that the Table is ready for Reconnaissance and keep the playable next action on available missions. For Shelter I, direct the player to the completed shelter.

## Implementation steps

- [x] Add `GirlSavior.Camp.Construction.Rules` in `Tests/CampConstructionTests.cpp`. Cover fresh campaign at 100/100, Liora with zero stock, another saved Camp heroine, 5/1, 6/0, 6/1, 8/0, both purchased levels and an invalid building ID. Assert exact missing and remaining quantities, prerequisites and which action is available.
- [x] Implement the shared evaluator and committed state reader. Exercise a transient support roster override and verify that it cannot satisfy either construction prerequisite.
- [x] Add catalog checks for a missing table or a missing or misgrouped material row. Read the actual Camp asset in a fresh Editor process and verify both material rows. A broken fixture preserves Resource Gathering mission resolution while both construction offers explain their unavailable state.
- [x] In 19B, verify active expedition, stale campaign ID and unread result at the purchase boundary. Check that the Table II reader becomes true after verified purchase and stays true after reload. A profile that buys Shelter I first keeps the Table II prerequisite false.

[19A execution record](Acceptance.md#19a-offer-rules-and-saved-catalog)

## Required skills

- `ue-cpp-foundations` and `ue-data-assets-tables` for stable types and material catalog validation.
- `girlsavior-progression-balance` for offer and economy rules. `ue-testing-debugging` and `ue-run-tests` for focused checks.
