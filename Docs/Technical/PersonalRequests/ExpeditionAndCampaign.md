# Step 23 — Request expedition and campaign

[Implementation plan](ImplementationPlan.md) · [Fixed Gathering route](../ResourceGathering/RouteAndPresentation.md) · [Campaign and checkpoints](../ExpeditionCheckpoints/ImplementationPlan.md)

## Request and run contract

Use the stable ring ID `LioraCopperRing` and request scene `C02_R01`. The completed acceptance scene and no banked ring or completed handover make the request available for selection. Store the Table choice as an opt-in draft for `ResourceGathering.Weapon`. Clear it when leaving that mission. The session validates it for fresh launch and destination admission and freezes it with the managed run. Continue reads the saved request even when leaving Camp without terminating the prior expedition.

In the fixed Gathering route, use the validated merge room after the early retreat point. Make the copper ring discoverable there as one interactable pickup using the existing interaction prompt and feedback. Keep the two caches, their objective, and the final gate independent. Use a deterministic source and find identity for that run, following the Region Map precedent in the loot component. The selected request is reconstructible from the checkpoint. A committed bag containing the ring restores the same identity and a depleted pickup.

## Settlement and handover

Add a distinct request find to `FGirlSaviorRunFind` and teach the bag, loot feed, report, checkpoint and terminal validators to recognize it. Accept exactly the expected find from the admitted request route. An admitted checkpoint that has the find cannot settle with the original find removed. Either extraction delivers one. Defeat delivers none. The banked ring can use the existing warehouse count keyed by `LioraCopperRing`. Stage its credit with the verified terminal report. Subsequent visits and replays derive handover from that positive count and lack of an existing completion.

`UGirlSaviorCampaignSaveSubsystem::CommitStoryWrite` owns the verified `C02_R02` handover. When the runner confirms completion, remove one ring and add the scene completion to the same campaign candidate. An interrupted or deferred scene keeps the ring on the previous verified bank. Reuse exact-intent reconciliation and the existing completion receipt for replay. Gate both purchases on the completed handover.

Bump campaign schema 15 to 16. Version request data in the checkpoint as needed by its codec, with an empty request for older checkpoints. Keep previous receipt values and enum ordinals stable. Structural and settlement checks reject malformed request identities, repeated finds and ownership that conflicts with campaign state. Reuse existing commit failure messages and recover through the current retry path.

## Focused checks

- Select Gathering without the request and verify its ordinary route and rewards. Select the request and verify one pickup after the early hub. Claim, checkpoint, Continue and verify one carried ring and a depleted source.
- Compare retreat with an empty bag, defeat carrying the ring, extraction carrying it, report retry and a cold reopen. Only verified extraction credits the warehouse. Retry the request after a defeat.
- Defer and save halfway through handover. Simulate a failed write and retry the exact completion. Verify a single debit, a single completion and both purchase gates opening together.

## Required skills

- `ue-cpp-foundations` for the reflected launch, find and campaign data.
- `ue-serialization-savegames` for bank and checkpoint migration and replay.
- `girlsavior-expedition-content-validation` for the fixed route binding and regression cases.
