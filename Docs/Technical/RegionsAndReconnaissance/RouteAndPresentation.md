# Fixed Reconnaissance route and expedition feedback

> This page describes the earlier playable design and its checks. The current design removes regional unlocks and uses four shared Camp paths. [Current design](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md).

[Step 20 plan](ImplementationPlan.md) · [Route vision](../../GameDesign/Mechanics/Expeditions/ExpeditionRouteVision.md) · [Navigation feedback](../../GameDesign/Mechanics/Expeditions/ExpeditionNavigationFeedback.md) · [Expedition HUD](../../GameDesign/Mechanics/Interface/ExpeditionHUD.md#цель-миссии-и-добыча)

## Saved content

Use the existing room, doorway, camera, Torch, encounter and navigation assets to author a fixed graybox. The proposed route has seven rooms. Construction, final interiors and new enemy roles have their own production steps.

| Order | Room ID suffix under `Reconnaissance.Borderland` | Binding and approach |
| --- | --- | --- |
| 1 | `.Start` | Shared spawn and initial checkpoint. The first open passage is readable from the spawn point. |
| 2 | `.Approach` | Ordinary encounter using the existing wave profiles. Forward passage and retreat remain open during waves. |
| 3 | `.EarlyHub` | Existing early extraction interaction. Place the return sign so it can also be found on the way back. |
| 4 | `.LandmarkOne` | First landmark on the main path, with an open approach and space to move away after E. Use a tall marked pillar silhouette for the graybox. |
| 5 | `.Traverse` | A short combat passage between landmarks. Keep the two-way route open and use existing wave assets. |
| 6 | `.LandmarkTwo` | Second landmark, with a low survey stand silhouette, an inward checkpoint position and a clear view of the forward gate and retreat. |
| 7 | `.Final` | A short quiet route behind the single final gate, with the final extraction and a valid checkpoint entry. |

- Proposed Reconnaissance mission `Reconnaissance.Borderland`, objective `Reconnaissance.Borderland.Survey`, landmark source IDs `Reconnaissance.Borderland.Marker.First` and `Reconnaissance.Borderland.Marker.Second`, map find ID `Reconnaissance.Borderland.Map`, and gate connection ID `Reconnaissance.Borderland.Gate.Final`. Set `RegionId = Abyss.Start`, `TargetRegionId = Abyss.Borderland`, and copy the matching rule and point IDs into the saved route. Use existing ordinary combat loot and XP rules, with the map as the posted objective reward.
- Save `/Game/Maps/TestMaps/ReconnaissanceBorderland` and `/Game/Data/DataAssets/Expeditions/DA_Expedition_ReconnaissanceBorderland`. Assign the existing combat GameMode, camera and encounter defaults, compatible room rules, checkpoint markers, navigation bounds and shared enemy roster. Use one placed encounter receiver and one `AGirlSaviorExpeditionRoute` with the exact mission ID. Bind the two named landmark points, `EarlyExtraction`, `FinalExtraction` and the final-gate connection in its fixed route data.
- Save `/Game/Maps/TestMaps/ResourceGatheringBorderland` and `/Game/Data/DataAssets/Expeditions/DA_Expedition_ResourceGatheringBorderland` for `ResourceGathering.Borderland` and `RegionId = Abyss.Borderland`. Duplicate the existing saved Gathering layout and mission asset through the Editor so actor and map references remap. Update the placed route's `MissionId` and the new definition's `MissionId` and `DestinationMap`. Retain the matching room, cache and gate bindings, loot profiles and checkpoint rules within that mission. Run-level loot and checkpoint identities remain scoped by mission and `RunId`. Reopen the duplicate and verify all map-local references point into its own world.
- Add both definitions to the existing `/Game/Data/DataAssets/Expeditions/DA_ExpeditionCatalog` after the established entries, and both worlds to `MapsToCook` in `GirlSavior/Config/DefaultGame.ini`. Follow `GirlSavior/Tests/AuthorResourceGathering18B.py` for deterministic, repeatable saved authoring, readback and traversal checks. Before saving, clear inherited actor references and mode-specific defaults copied from the source room kit or map.

## Saved route admission

- In `Expeditions/GirlSaviorExpeditionRoute.h/.cpp`, bind a fixed Reconnaissance manifest in `BindRoute` using the destination encounter and trusted mission spec. Reuse shared room connection validation, the fixed-route validation pattern in `Expeditions/Rooms/GirlSaviorFixedResourceGatheringRouteValidation.cpp`, and shared gate/navigation binding. Preserve existing linear room modes and the Gathering and Rescue manifests. Keep the Reconnaissance selection profile and generated-layout fixtures available to their existing tests.
- Require a single start, early hub, first and second landmark rooms and final room in that order. Resolve room and actor IDs against the admitted map, even if the actor discovery order differs. Reject absent, duplicate or wrong-kind points, misbound rooms, mismatched source IDs, split or overlapping action volumes, missing or unsafe resume markers and final volumes outside the final room. Validate reciprocal room joins and the exact gate connection; with that connection closed, the final room is unreachable and both landmark approaches still reach the early exit. Restore failures use the existing managed destination recovery before enabling player input.
- Verify saved `NoCollision` and navigation influence for markers, blocking collision and navigation modifiers for the gate, and normal capsule traversal in both directions. Use local NavMesh queries, direct seam sweeps, and in-world traversal with the real character. Confirm the closed gate blocks movement and the opened gate enables the final passage and exit. [Saved asset lessons](../Lessons/CodeAndSavedAssets.md) · [Evidence lessons](../Lessons/FixturesAndEvidence.md)

## Objective presentation

| Verified state | In the world, HUD and bag |
| --- | --- |
| `0/2` | «Активируйте ориентиры» and `0/2`. Landmark one offers E. If approached first, landmark two shows «Сначала активируйте первый ориентир». Early extraction remains usable and final extraction is gated. |
| `1/2` | A short local confirmation at the first landmark and a lasting active mark. HUD shows `1/2`. Landmark two offers E. Retreat signs still lead back to early extraction. |
| `2/2` | Both points read as surveyed, HUD shows goal completion and «Вынесите карту», and the bag and loot feed show one `Карта региона`. Navigation points forward once the final gate opens. The early exit stays valid for retreat with the map. |

In `Expeditions/GirlSaviorExpeditionInteractionPoint.h` append a typed `ReconnaissanceLandmark` point kind and reuse the world-local pawn/range checks and E input. Route the interaction through `FindNearestAvailablePoint`, `GetInteractionView` and `TryInteract`. An out-of-order point can expose the explanatory hint without authorizing activation. Draw the objective via the existing `Encounters/GirlSaviorCombatHUD.cpp` and route navigation via `Expeditions/GirlSaviorExpeditionNavigation.cpp`. Drive bag and feed from the [typed find](Persistence.md#run-state-and-map-identity). Rebuild presentation silently on Continue and play the local response and loot notification only after the corresponding live verified transition.

Give the landmarks different outlines and inactive/active shapes, and use existing localized text and interaction styles. Verify both silhouettes and the retreat sign with the base Torch and sound muted. Allow clear approach, standing reach and lateral escape. Keep attack warnings ahead of landmark and gate accents during live combat.

## Implementation steps

- [ ] In 20B, cover the fixed route binding and state interfaces with native fixtures. Add `GirlSavior.Expeditions.Reconnaissance.Route` cases for missing and swapped points, invalid volume or marker, gate bypass, lost early connection, second-before-first and duplicate interaction. Record the expected rejection or unchanged state before implementing the binding.
- [x] Save and reopen the two real worlds and catalog in 20C. `GirlSavior.Expeditions.Reconnaissance.SavedContent` verified exact packages, receivers, IDs, player start, gate, exits and both native route bindings. The saved-world authoring check swept the capsule and queried navigation at the joins and retreat approaches. [20C evidence](Acceptance.md#20c--saved-routes-and-region-selection)
- [ ] Walk the saved route from the Table in rendered PIE. Show the landmarks from their approaches, traverse from `1/2` back to the early exit, walk to landmark two, and check its gate and bag feedback. Validate extraction reach and exit prompts on foot under the base Torch. Repeat the late route and withdrawal with live attacks to check that retreat remains physically possible and the feedback keeps attack warnings legible. [Scenario matrix](Verification.md#scenario-matrix)

## Required skills

- `level-design`, `girlsavior-expedition-world-assembly`, `girlsavior-expedition-content-validation` and `ue-physics-collision` for room placement, saved assets, gate and paths.
- `ue-actor-component-architecture`, `ue-blueprint-fundamentals` and `unreal-engine-skills-for-codex:unreal-mcp` for interaction points, authored components and saved editor readback.
- `gamedev-hud-engineer`, `ue-ui-umg-slate`, `girlsavior-game-feel-and-juice` and `girlsavior-visual-review` for in-world cues, HUD, bag and loot feed.
- `ue-testing-debugging` and `ue-pie-python` for content validation and rendered traversal.
