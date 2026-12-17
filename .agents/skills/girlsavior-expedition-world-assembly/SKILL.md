---
name: girlsavior-expedition-world-assembly
description: Use when implementing or reviewing modular expedition rooms in GirlSavior UE 5.9, including room joins, Level Instances, runtime room loading, rescue and extraction connectivity, and layout restoration.
metadata:
  engine-version: "5.9"
---

# GirlSavior expedition world assembly

Start with the [live route and mission assets](../../../Docs/Technical/Architecture/EntryPoints.md#camp-and-expedition-table) and [room connection standard](../../../Docs/GameDesign/Mechanics/Expeditions/ExpeditionRoomConnections.md). MainMenu opens SeamlessWorld. The Table saves preparation. Cross the physical mission entrance, walk both galleries, enter the safe ward and verify the mission and projected layout. Check return and restore at the same entrance. Use [extraction checks](../level-design/references/girlsavior-expeditions.md#extraction-checks) for route changes.

## Choose the room representation

Prefer the current mission definition and streamed shell. The following [historical fixtures](../../../Docs/Technical/Roadmap/PlayableBaseline.md#expedition-room-assembly) isolate joins and old travel. They cannot establish current campaign behavior.

| Work | Starting point |
| --- | --- |
| 12, prove room joins | Hand-place two differently sized graybox rooms in one expedition map. Use their shared grid, floor pivot, centered openings and allowed quarter turns. Test a straight join, a turn, an unused opening sealed by a wall, and a paired opening with one shared gate. |
| 13, fixed rescue route | Hand-assemble the approved two-branch layout. Use an authored Level Instance if a room needs in-context editing and reuse of several actors. Keep the route resident during the run. |
| 14, bounded procedural assembly | Choose the route, fit and validate the modules, then place them. Use reusable actors for rooms whose geometry and markers fit that representation. Consider `ULevelStreamingDynamic` when the templates need to be authored as separate map packages. Keep both branches and the return route resident in the first experiment. |
| Decorative static geometry | Consider a Packed Level Actor for visual mesh assemblies. Use ordinary gameplay actors for doors, markers, triggers, spawners, rescue objectives and extraction points. Verify collision after packing. |

Only the old fixtures use the separate expedition map handoff. World Partition, Data Layers and HLOD become relevant when a larger map has a measured need for spatial loading, content sets or distant rendering. Door state, objective completion and exit availability belong to expedition gameplay.

## Admission and doors

1. Validate the resolved plan before starting play. Check unique room instance IDs, pairs of stable opening IDs, allowed transforms, matching thresholds and heights, overlap, unused wall inserts, and one gate per linked opening pair. Identities remain distinct when the same room template is placed twice.
2. For dynamic map rooms in the installed UE 5.9 Release, `ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr` takes a soft world reference and a transform in C++. The success flag confirms the map was found and added to the streaming list. Use `ULevelStreaming::OnLevelShown` and `IsLevelVisible()` to track world visibility. Then confirm gameplay actors have registered and the required entry, collision, door states, camera bounds and navigation are usable before releasing the player. Handle a room already shown when observation begins. Verify the room packages are present in a packaged build.
3. Treat a failed or incomplete room load as a setup failure. Release partial room instances and registrations, reject stale callbacks for another world or run, and use the existing launch recovery flow. [Expedition session and route ownership](../../../Docs/Technical/Architecture.md)
4. For the two-branch rescue fixture, test both branches and traverse both in one outing. With the forward gate closed, leave active rescue and reach the early exit. Confirm a usable reinforcement approach and verify that the final exit is inaccessible until completion. Open the shared gate, reach the final exit along the quiet passage, and verify the path from the gameplay camera with the base Torch. Check the hero and enemy navigation across open joins and collision on both sides when the gate is closed. For a dynamic Recast gate, wait for each navigation update. While closed or reclosed, require both cross-gate path queries to fail or remain partial. While open or reopened, require complete paths in both directions. Confirm physical traversal by the hero and enemy in the open state. Use the existing [Release room witness](../../../Docs/Technical/Unreal59ReleaseVerification.md#graphics-diagnostics) as the fixture example.

## Reproduce and resume

For suspected generation bias or repeated layouts, use [generated layout review](../girlsavior-expedition-content-validation/references/generated-layout-review.md) to capture the selection inputs, resolved layout and fallback reason before diagnosing admission, placement or replay. Reproduce geometry failures with the resolved failing layout and an applicable known-good control.

For a generated route, use the [checkpoint route contract](../../../Docs/Technical/ExpeditionCheckpoints/RouteAndObjectives.md) for saved layout and restore order. Apply the same route admission checks after restore. Compare a short and a long assembly, and exercise a missing room package, a mismatched join and a blocked retreat in a test build. [Checkpoint acceptance](../../../Docs/Technical/ExpeditionCheckpoints/Acceptance.md) · [Room connection playtest](../../../Docs/OpenItems/GS-035-ExpeditionRoomConnections.md)

## Engine references

- Installed UE 5.9 Release headers under `Engine/Source/Runtime/Engine/` include `Classes/Engine/LevelStreamingDynamic.h`, `Classes/Engine/LevelStreaming.h`, `Public/LevelInstance/LevelInstanceActor.h` and `Public/PackedLevelActor/PackedLevelActor.h`. Recheck the API and behavior when changing engine builds.
- [Epic Level Instancing](https://dev.epicgames.com/documentation/en-us/unreal-engine/level-instancing-in-unreal-engine) · [Epic Level Streaming](https://dev.epicgames.com/documentation/en-us/unreal-engine/level-streaming-overview-in-unreal-engine) · [Epic World Partition](https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition-in-unreal-engine)
- [Kevin Buckley's Levels and World Partition skill, reviewed revision](https://github.com/kevinpbuckley/unreal-engine-skills/tree/4cc51e6fa4a277f846ae2c5771a5ac7743e491a8/skills/core/ue-levels-and-world-partition)
