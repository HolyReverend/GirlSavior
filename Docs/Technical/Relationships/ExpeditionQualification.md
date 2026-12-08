# Later expedition objective qualification

[Step 22 plan](ImplementationPlan.md) · [Relationship rule](../../GameDesign/Mechanics/Heroines/HeroineRelationships.md#как-развиваются-отношения) · [Expedition settlement](../ExpeditionSettlement/ImplementationPlan.md) · [Checkpoint resume](../ExpeditionCheckpoints/ResumeAndAcceptance.md)

## Commit boundary and ordering

1. In `Save/GirlSaviorCampaignSaveSubsystem.cpp`, extend `UGirlSaviorCampaignSaveSubsystem::TryCommitExpeditionResult` after existing live and archived receipt resolution and exact retry handling. After validating the new request against the admitted run and route, use `CanonicalRequest.Objective.bCompleted` before moving the canonical request into the receipt. This flag already represents progress for the main objective. It can be true on a defeat result.
2. Set `Candidate.State.Story.LioraClosenessQualifyingRunId = CanonicalRequest.RunId` when it is still invalid, the committed trust episode `C02_S01` exists, and the canonical terminal report has a completed goal with a matching verified active expedition checkpoint. The committed trust write requires Camp with no active expedition or pending report. A managed run verifies an initial checkpoint before combat input and Continue keeps the same run. Those two conditions establish that trust preceded the qualifying run, including through a suspended visit to Camp.
3. Use the same candidate that records the result receipt, sets Camp as resume destination, clears the active checkpoint and records the pending result. The ordinary save result and travel handshake own retries and publication. Camp offers closeness after the pending report is acknowledged. A pause-menu return using `UGirlSaviorExpeditionSessionSubsystem::RequestLeaveToCamp` suspends the expedition and preserves its checkpoint. Qualification waits for terminal settlement.

The hook consumes the canonical terminal snapshot checked by `MatchesActiveExpedition`. A supported route may advance beyond the last checkpoint before a terminal result. Report eligibility comes from the main objective and is independent of ending, extraction rewards, rescued heroine support slot assignment and regional delivery. Old receipts, archive entries, acknowledgement, direct map visits and bare legacy/test settlements without an admitted checkpoint never create new qualification.

## Existing objective sources

| Route | Current source consulted by terminal settlement |
| --- | --- |
| Resource Gathering | The second marked cache completes the main objective. The first cache and early retreat are the incomplete control. |
| Reconnaissance | The second surveyed landmark completes the objective. Map extraction and region unlock are separate settlement consequences. |
| Liora rescue | The durable evacuation receipt supports the completed objective. The first rescue comes before trust. A retry of that result cannot qualify. |
| Hunt and other managed mission cards | Use the admitted route's existing objective snapshot, such as the verified marked kill on Hunt. |

Use the existing objective producers in `Expeditions/GirlSaviorExpeditionRoute.cpp` (`DescribeObjective`) and `Expeditions/GirlSaviorExpeditionRouteCheckpoint.cpp`. Keep objective producers, reward arithmetic, checkpoint revision and receipt encoding under their existing owners.

## Focused regression steps

- Add `GirlSavior.Save.Campaign.Relationships.QualifyingExpedition` alongside the existing campaign settlement tests. Use the fixture paths in `Tests/CampaignSaveTests.cpp` for Gathering, Reconnaissance and complete reports. First complete a managed run before trust, then finish trust and replay the old request. Expect an invalid qualifying ID even when the old receipt remains in the current bank.
- After trust, settle separate incomplete Gatherings with early retreat and defeat. Expect no qualification. On a valid later managed run verify the completed terminal snapshot on defeat with both Liora support slots unassigned. Expect exactly that run ID in the same committed generation as its terminal receipt. Run a successful extraction control and a completed Reconnaissance defeat with the region still locked.
- Exercise incomplete and complete resumed checkpoints and a pause return before terminal settlement. Include a validated terminal report ahead of the checkpoint via an existing route that allows it. Verify a new qualifying result cannot replace the original ID. Reject a mismatched checkpoint or invalid report through the normal settlement guards.
- Fault the terminal write before confirmation and during readback. Verify the prior state publishes neither new receipt nor qualification on an unchanged failure. Reconcile the exact request and cold reopen with unread report, then acknowledge it. Confirm one receipt, one qualifying ID, the existing result totals, and closeness visible after acknowledgement.

## Required skills

- `game-quest-narrative-architect` for prerequisite ordering and the promised consequence.
- `ue-serialization-savegames` and `save-systems` for the terminal commit and retry boundary.
- `test-driven-development`, `ue-testing-debugging`, `ue-run-tests` and `girlsavior-expedition-content-validation` for route controls and saved end-to-end entry points.
