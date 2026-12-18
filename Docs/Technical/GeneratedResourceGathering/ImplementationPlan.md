# Step 29 · Generated Resource Gathering

> This page describes the earlier playable design and its checks. The current design removes regional unlocks and uses four shared Camp paths. [Current design](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md).

The ordinary Expedition Table launches generated routes for the starting-region and Borderland Gathering cards. Both marked caches, both return points, the optional final chest and Liora's selected request follow the existing Gathering rules. The player accepted the starting region before the Borderland card switched to its own catalog. [Roadmap](../Roadmap/PlayableBaseline.md#step-29) · [Gathering design and authoring contract](../ResourceGathering/RouteAndPresentation.md) · [Personal request contract](../PersonalRequests/ExpeditionAndCampaign.md)

## Architecture

Unreal Engine 5.9 builds each new route from the saved card policy, existing Gathering type profile and a regional assembly catalog. The current materializer places resident room modules and binds Gathering objectives to them. The existing route, loot, checkpoint and settlement owners consume the admitted layout. Continue reads the exact saved layout and request. The authored map for each card provides its preflight fallback. [Current architecture](../Architecture/CampaignAndExpeditions.md) · [Generated launch and replay](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/LaunchAndReplay.md)

Use the existing two-branch Gathering topology and retain its stable mission, objective and cache identities. Each regional card uses its own catalog, shell and authored fallback. Step 29 reuses the current room kit and the published type tuning. Procedural interiors, new reward rules, rescue changes and generation for other mission types are outside this step.

## Delivery order

- [x] **29A. Launch, route and checkpoint support.** Add a focused regression for the Gathering graph and launch policy, then extend the current admission path and Gathering bindings. Verify the legal and invalid combinations without editing any existing card policy. [Runtime and replay](RuntimeAndReplay.md)
- [x] **29B. Starting-region content.** Create the catalog and shell, reread them cold, and prove that the authored fallback matches the saved card. Turn on the starting-region policy and test it through the ordinary Table. [Catalog and shell](CatalogAndShell.md)
- [x] **29C. Starting-region verification and acceptance.** Run the generated layouts, saved controls, settlement and request cases in Automation, rendered PIE and Win64 Development. Keep the player test build available through acceptance. [Player verdict](Execution.md#starting-region-verdict)
- [x] **29D. Borderland content and parity.** The separate Borderland catalog and shell passed access after Reconnaissance, authored fallback, generated parity and cold Continue checks. The player completed and accepted Borderland on 2026-12-10. [Player verdict](Execution.md#borderland-player-acceptance) · [Verification matrix](Verification.md)

## Acceptance

The intended route has a protected entry, a distinct first cache and early exit before the fork, two traversable branches, a merge with the selected ring pickup, a second marked cache on the common path and a final room gated by the verified second cache. At comparable progress, independent departures can use measurably different placed routes. Either exit credits the appropriate run once. Continue freezes the route and gate, cache, enemy and ring state at the recorded checkpoint. Missing or invalid generation resolves the verified authored route for the same card or recovers without publishing a run. [Acceptance cases](Verification.md)

## Required skills

- `writing-plans` and `stage-orchestrator` for the plan, sequential rollout and execution record.
- `girlsavior-expedition-world-assembly` and `girlsavior-expedition-content-validation` for authoring, admission and saved layouts.
- `ue-serialization-savegames` for checkpoint compatibility and the settlement boundary.
- `ue-run-tests`, `ue-pie-python`, `ue5-performance-packaging` and the `unreal-qa` agent for technical acceptance.
