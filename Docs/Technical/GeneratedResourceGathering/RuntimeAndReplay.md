# Step 29 · Runtime and replay

[Delivery plan](ImplementationPlan.md) · [Catalog contract](CatalogAndShell.md) · [Verification matrix](Verification.md)

## Launch and fallback

In `Expeditions/Rooms/GirlSaviorGeneratedExpeditionLaunch.h/.cpp` add `IsSupportedGeneratedCatalogPath(const FGirlSaviorExpeditionSpec&, const FSoftObjectPath&)` and `GetGeneratedExpeditionObjectiveId(const FGirlSaviorExpeditionSpec&)`. Keep both existing Liora catalogs and the rescue teaching policy. Allow an exact Gathering catalog path for each mission and region pair. A compiled registration includes its shell package for input hold and admission. Only a Gather card's own catalog, shell, profile and objective can be used together. The objective identity is `ResourceGathering.ObjectiveId`. Reject teaching mode for Gathering in `GirlSaviorExpeditionDefinition.cpp`.

In `GirlSaviorExpeditionSessionSubsystem.cpp` apply the same identity checks to records and pass the card's catalog through `TryPrepareGeneratedExpeditionLaunch`. Fresh departures use the existing seed, progress, frozen loadout and type snapshot. Prepare the replacement room steps and dependencies on the candidate after a layout fits. Assert a `PassThrough` step for each room except `FinalExit`, which is the one `RewardRoom`. Check the expected selected request against the validated shape before travelling. Existing trial attempts stay bounded.

When preflight cannot fit Gathering, verify that the chosen catalog references the selected authored definition and that the map contains the matching validated encounter, two branches, two marked cache sources and final gate. Restore the authored spec on the candidate and log a Gathering fallback with seed and failure reason. Capture it through the fixed-map checkpoint flow. Continue for this fallback uses the saved authored map and markers, so it remains playable if the generator fails again. If the fallback is invalid, reject preflight and keep preparation. If the shell fails live readiness, use the existing no-publication recovery and remove its partial bindings.

## Graph and materialization

Extend the Gathering branch of `GirlSaviorExpeditionAssemblyGraph.cpp` so both paths pass the early hub before the fork, reunite in a separate merge room and cross `ResourceCache → FinalExit` through the one objective gate. Reject pockets that would break the Gathering topology, blocking puzzles, and missing branches. Validate the early and shared slot objective IDs against the mission cache IDs when admitting the catalog. Derive fork and merge from the common prefix and suffix. Use the first room on each branch as the quiet and risky branch witness. The same role and connection checks apply to recorded layouts.

Reuse shared room and seam creation in `GirlSaviorExpeditionLayoutMaterializer.cpp`. Add a Gathering payload placement path for the staging shell's safe area, exits, cache actors and fork cues. Bind the early/shared/final cache in its room, preserving each saved definition and changing its required room to the live slot. Use the admitted manifest and gate to fill the Gathering route binding. Reuse `TryResolveFixedResourceGatheringRoute` with the prepared room list and live binding so the authored and materialized worlds obey the same physical and gameplay rules. Validate active floor, joins, gate collision, navigation, distinct interaction volumes and marker reachability before releasing input. Clear transient actor references and restore all moved actors and cache room IDs on rejection.

When the selected request is `LioraCopperRing`, reserve the merge room and use its deterministic safe return marker through `BindCheckpointRoute` and the existing checkpoint marker selection. Use the existing pickup actor and identity. The valid marker and its transform participate in the route binding signature. An invalid marker prevents the run from publishing. Omit the pickup in ordinary Gathering and Borderland. [Existing request and settlement](../PersonalRequests/ExpeditionAndCampaign.md)

## Checkpoint contract

Extend `TryPrepareGeneratedCheckpointLaunch` to admit the recorded Gathering catalog and mode; resolve the required room plan and dependencies from the record. Check catalog revision and recorded objective, region, sources and destination using the same launch registration even when the current card policy is Authored. Preserve the existing format and validation of previous authored and Liora records. Keep each active catalog revision and the content IDs its saves need. New layouts serialize using the existing assembly fields. Record both exits and three cache sources with their room and stable ID at `TryCaptureGeneratedLayoutSources`. Keep the request and its source under the existing checkpoint request and binding-signature fields. Both load paths must revalidate live identities before applying any saved flag. A changed or unavailable record fails without writing progress or choosing a fresh layout.

Reuse the existing early-cache projection and qualifying checkpoint contract. Confirm the shared cache through the existing verified claim, which publishes `2/2`, objective XP and the open final gate together. Keep the optional chest's resolved unique draw in the bag snapshot. Ring pickup, carried item restore, loss at defeat, credit at extraction and debit on verified handover keep their existing owners. [Gathering persistence](../ResourceGathering/Persistence.md)

## Required skills

- `ue-cpp-foundations`, `ue-gameplay-framework` and `girlsavior-expedition-world-assembly` for admitted ownership and actor cleanup.
- `ue-serialization-savegames` for generated and pre-rollout checkpoint replay.
- `test-driven-development`, `ue-testing-debugging` and `ue-run-tests` for the mission-specific regression and existing suite.
