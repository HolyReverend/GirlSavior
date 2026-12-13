# Step 27 · Fixed test expedition

Deliver a repeatable, authored test departure from the ordinary Camp Table in
Editor and packaged non-Shipping builds. Start with a copy of the accepted
two-branch Liora rescue. The same card can point to a different authored test
scenario after a content edit.

[Accepted roadmap scope](../Roadmap/PlayableBaseline.md#step-27) ·
[Accepted authored route](../FixedTwoBranchRescue/Acceptance.md) ·
[Campaign and expedition architecture](../Architecture/CampaignAndExpeditions.md) ·
[Route assembly design](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRouteAssembly.md)

## Scope and implementation choices

- Give the test card, mission definition and saved map distinct identities.
  Keep the original Liora campaign card, route admission and opt-in
  Development generation as the baseline for step 28.
- Every test departure uses a fresh, memory-backed campaign with the starter
  loadout, no purchased stats and no support. The route can complete its
  normal checkpoint, rescue and result transactions in that campaign.
  Its history lasts through the result screen. Leaving during combat ends
  the test attempt. Main Menu Continue always refers to the ordinary campaign.
- Use a separate cook profile to include the dedicated directory in
  non-Shipping packages. The ordinary cook excludes the directory by default.
  A packaged development player can choose the card without a launch flag.
- The package uses existing room, UI and gameplay assets. Normal generation
  rollout and Blender integration belong to their own roadmap steps.

## Delivery order

| Pass | Depends on | Work and gate |
| --- | --- | --- |
| 27A | Accepted step 26 | [Author the map and mission](AuthoredContent.md). Reopen both packages and verify the cloned route and no campaign asset edits. |
| 27B | 27A | [Publish and admit the Table card](TableAndAdmission.md). Check fresh and rescued campaign selection plus raw map and reserved checkpoint rejection. |
| 27C | 27B | [Isolate the campaign lifecycle](CampaignIsolation.md). Check the first checkpoint, evacuation, both exits, one defeat, failed travel, return, result acknowledgement and main campaign state. |
| 27D | 27C | [Cook and verify](PackagingAndAcceptance.md). Exercise the Camp entry point in rendered PIE and Win64 Development, inspect both archives, check Shipping admission and record player acceptance separately. |

Use the [execution record](Execution.md) for status and evidence.
Pending cross-stage regressions belong to [GS-022](../../OpenItems/GS-022-SaveProgressPlaytest.md)
or [GS-036](../../OpenItems/GS-036-ExpeditionRoomSelection.md) when applicable.

## Review focus

- Compare complete mission and route identities across the Table, destination,
  checkpoint and settlement. Include direct travel with no trusted Table token.
- Complete the final exit twice in the same process, including from a campaign
  that already rescued Liora. A previous test receipt must allow a fresh run.
- Assert the ordinary campaign's ID, generation, Continue destination and
  bank hashes through results, abandonment and process restart.
- Compare both package inventories with a positive control for the campaign
  Liora route and its dependencies. Try a reserved mission ID with an existing
  campaign map so package absence alone cannot satisfy the admission test.

## Required skills

- `stage-orchestrator`, `writing-plans` and `executing-plans` for the
  ordered work and the execution record.
- `girlsavior-expedition-world-assembly` and
  `girlsavior-expedition-content-validation` for authored route readback.
- `ue-serialization-savegames` and `save-systems` for storage and Continue.
- `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python`,
  `ue5-performance-packaging` and `verification-before-completion` for evidence.
