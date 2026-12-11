# Step 31 · Generated Hunt

The repeatable Stonebreaker card at the Expedition Table generates the route around its authored target arena after the active campaign records Liora's rescue. The marked Stonebreaker, backward retreat, gate, awards, and Camp settlement follow the current Hunt rules. Generated Continue opens the route already recorded by the campaign.

[Roadmap step 31](../Roadmap/PlayableBaseline.md#step-31) · [Route design](../../GameDesign/Mechanics/Expeditions/ExpeditionRouteVision.md#что-меняется-по-типу-вылазки) · [Hunt route](../EliteHunt/HuntRoute.md) · [Rewards](../EliteHunt/RewardsAndSettlement.md) · [GS-033](../../OpenItems/GS-033-EliteEnemiesPlaytest.md) · [GS-022](../../OpenItems/GS-022-SaveProgressPlaytest.md)

## Delivery order

| Pass | Deliverable | Gate |
| --- | --- | --- |
| 1 | [Launch and checkpoints](LaunchAndCheckpoint.md). Register the saved mission with the shared resolver and write its Hunt-specific graph and binding checks. | Incompatible profile, target, gate and replay metadata fail before admission. |
| 2 | [Rooms and encounters](RoomsAndEncounters.md). Materialize the authored payload, variable 24 m route, ordinary profile-driven waves and exits. Author and reread the saved shell and catalog. | Both geometries admit at each supported length. The arena retreat stays open and the target gate starts closed. |
| 3 | [Verification](Verification.md). Activate the policy after saved assets pass readback, then run Automation, PIE and cooked witnesses. | Actual Table departure, pre-kill and post-kill Continue, settlement and re-entry are checked before requesting player acceptance. |

Use the installed UE 5.9 Release and the existing Camp, assembly, combat and save systems. This pass covers one card. Branch and room-size rollout, new elite content, combat balance and art production follow their own roadmap entries. The optional-elite case is a negative test of kill credit. The saved catalog varies ordinary encounters and reserves elite content for the marked arena.

## Required skills

- `stage-orchestrator` for the whole step and its execution record.
- `girlsavior-expedition-world-assembly` and `girlsavior-expedition-content-validation` for room fitting, saved assets, admission and cook.
- `ue-run-tests` for fresh Automation results.
