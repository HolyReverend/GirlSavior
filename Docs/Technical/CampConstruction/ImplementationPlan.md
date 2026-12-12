# Camp construction implementation plan

**Goal** — Implement [roadmap step 19](../Roadmap/PlayableBaseline.md#c-progress-between-expeditions). After rescuing Liora, the player can compare, fund and buy either Expedition Table II or Living Shelter I at the saved Expedition Table.

**Architecture** — The Camp controller projects offers from a verified campaign snapshot. The campaign save subsystem commits the warehouse debit, level and purchase receipt together. The Table and the marked shelter site display the committed levels. Step 20 reads Table II as its construction prerequisite.

**Tech stack** — Unreal Engine 5.9 Preview, native GirlSavior C++, UMG, the existing dual-bank campaign writer and the saved Camp map. [Project architecture](../Architecture.md) · [Implementation rules](../ImplementationRules.md)

**Design** — [First construction choice](../../GameDesign/Mechanics/Camp/ShelterDevelopment.md#первый-выбор) · [Expedition Table feedback and focus](../../GameDesign/Mechanics/Camp/ExpeditionBoard.md#отклик-и-фокус) · [Camp layout](../../GameDesign/Mechanics/Camp/CampInteraction.md#планировка-и-быстрый-путь-к-вылазке) · [Campaign saves](../../GameDesign/Mechanics/Progression/SaveProgress.md#что-сохраняется-в-лагере)

## Scope and dependencies

- Step 18 supplies repeatable Resource Gathering, route rewards, verified settlement and the saved Table. Use the actual post-rescue warehouse for the main playtest. Use the design’s separate zero-stock control to check the arithmetic. [Step 18 evidence](../ResourceGathering/Acceptance.md#18c-execution-record)
- Show both works before rescue so the player can read their conditions. Buying Table II provides the construction prerequisite for Reconnaissance. The mission, map objective and region discovery arrive in step 20.
- Give Living Shelter I a visible graybox shelter and a place for later personal scenes. The Campfire introduction and personal stories follow their own roadmap steps and scene conditions. The rigged Liora import remains scheduled for asset pilot step 54. [Scene locations](../../GameDesign/Mechanics/Heroines/HeroineRelationships.md#где-проходят-сцены) · [Asset production pilots](../Roadmap/AssetProduction.md)
- Keep the working Missions, Preparation and Weapon Loadout flow. The approved Buildings mockup informs the new tab. Workshop II, Shelter II, Campfire expansion and the final interface kit belong to their owning steps or design work.

## Delivery order

| Pass | Deliverable | Gate for dependent work |
| --- | --- | --- |
| 19A | [Offer rules and campaign read model](PurchaseRules.md#implementation-steps) | Focused tests establish rescue gates, exact costs, wallet projections and Table II eligibility. |
| 19B | [Atomic purchase, retries and save compatibility](CampaignPersistence.md#implementation-steps) | The writer verifies debit and level in one generation. Fault cases, genuine old inputs and the older reader pass before UI integration. Capture the old reader and fixtures before modifying the codec. |
| 19C | [Buildings tab, feedback and saved Camp bindings](TableAndCamp.md#implementation-steps) | Reopen the saved map and inspect its bindings. Run the normal E interaction with mouse and keyboard in rendered PIE. Show both site states and preserve the Table draft. |
| 19D | [Integrated verification and player acceptance](Verification.md#execution-and-evidence) | Complete full Automation, saved-map PIE and fresh Win64 Development checks. The user records the independent playtest verdict before closeout. |

## Integrated acceptance

- From the saved Camp Table, show the cost, exact shortage or remaining stock, current and next levels and immediate benefit for both offers. The player can enter Resource Gathering when short and buy either affordable offer after rescue.
- Complete both purchase orders through normal Table interactions. After each confirmed purchase, the UI and the relevant place in Camp reflect the new level. The second offer uses the updated stock.
- Reject insufficient funds, stale confirmations and duplicate charges. After a cold restart, show the same committed levels, debits and next action. An interrupted write recovers to a complete old or new snapshot.
- Table II ownership changes the construction prerequisite for step 20 from false to true. Shelter I alone leaves it false. Continue, pending results, repeatable Gathering, existing stations and heroine support retain their normal entry points.
- Record the real rescue balance, credited resources, time and run count for both orders. Record the separate zero-stock control and any balance findings in [GS-007](../../OpenItems/GS-007-ShelterEconomy.md). The [verification matrix](Verification.md#purchase-and-economy-matrix) defines the starting states and expected results.

## Review focus

| Case | Owning check |
| --- | --- |
| A genuine legacy rescue lacks a modern evacuation receipt | [Rescue eligibility and genuine v3](CampaignPersistence.md#compatibility) |
| A write reaches disk but its readback fails | [Exact retry and cold restart](CampaignPersistence.md#implementation-steps) |
| Both cards use the same material and a stale second click arrives | [Reprojection and exact shortages](PurchaseRules.md#implementation-steps) |
| A saved map loses a site reference or a Buildings binding | [Cold saved-content readback](TableAndCamp.md#saved-map-and-assets) |
| The player returns before finishing Gathering or restarts after either purchase | [Purchase and economy matrix](Verification.md#purchase-and-economy-matrix) |

## Required skills

- `stage-orchestrator` for executing the whole step under the [project workflow](../../../AGENTS.md).
- `ue-serialization-savegames` for the campaign write and compatibility. `ue-ui-umg-slate` for the Table tab and player input.
- `girlsavior-progression-balance` for the paired economy checks and observed player pacing.
- `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python`, `ue5-performance-packaging` and `verification-before-completion` for execution evidence and acceptance.
