# Step 44 · Deep Masonry

Make the Abyss feel enclosed while a player under the base Torch can tell a real path from an impossible blind bay. [Playable baseline](../Roadmap/PlayableBaseline.md#step-44) · [Room design](../../GameDesign/Mechanics/Expeditions/AbyssRoomDesign.md#как-собирать-комнаты) · [Approved plates](../../../Arts/Visions/Abyss/Walls/PromptsAndReferences.md) · [Execution](Execution.md)

Checked 13 December 2026 against UE 5.9 Release, [architecture](../Architecture.md), [generated shells](../../Pipelines/GeneratedRoomAssets.md), [step 43](../AbyssFloor/Execution.md#foreground-wall) and the user's procedural mesh and material direction. Today's generated modules use paired cube visuals and blockers. The bright rectangular end faces and solid foreground strip compete with movement and attack cues. Replace the visible shell at layout assembly, including capped sides. Preserve the accepted floor, trap, opening IDs, navigation, shared insert, darkness, combat and Continue contracts. Step 45 owns moving leaves and frame mechanisms. [Steps 94–96](../Roadmap/Graphics.md#post-integration-lighting) cover lighting on integrated assets. [Interior dressing checks](../../OpenItems/GS-040-ExpeditionRoomInteriors.md) remain open. The fixed expedition stays a regression control. No Blender handoff or saved map replacement.

## Delivery order

1. **Survey and lock dimensions.** Compare all five wall plates, the [gate comparison](../../../Arts/Visions/Abyss/Environment/GateStates-v1.png) and the occluded warning above. Audit saved modules, catalog standards, floor edge and camera channel. Confirm the [input contract](Assembly.md) before generating geometry.
2. **Build stone and surface.** Implement the independent [side recipe](Masonry.md) and [editable material](Surface.md) against the same vertex format. Require bounds and winding checks and a saved graph with a successful shader compile before visual sign-off.
3. **Assemble and fade.** Install four local sides after module construction, suppress replaced visuals, keep blockers and bind camera-only probes as specified in [assembly](Assembly.md). Require a successful Editor build, asset reload and [native tests](Verification.md) before handing over a stable revision.
4. **Play and compare.** Run the [rendered and packaged matrix](Verification.md), review frames at play distance, correct regressions and repeat affected checks. Track human recognition in [GS-009](../../OpenItems/GS-009-ArtDirection.md), dressing in [GS-040](../../OpenItems/GS-040-ExpeditionRoomInteriors.md), lighting in [GS-026](../../OpenItems/GS-026-TorchAndCampfires.md) and target cost in [GS-043](../../OpenItems/GS-043-GraphicsPerformanceBudget.md).

Accept when the same seed restores the same fitted stone, variation is visible on another departure, all four anomalies can occur on solid bays, the floor continues only at real links and the foreground yields to the hero and warnings while retaining the boundary and closed-side shadow. Record player verdict separately. After acceptance follow [build cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance) and advance the roadmap.

## Required skills

Use `stage-orchestrator` for ownership and gates, `girlsavior-procedural-objects` and `ue-procedural-generation` for stone, `ue-master-material-authoring` for surface controls, `girlsavior-expedition-world-assembly` for joins, `girlsavior-art-direction-and-readability` and `girlsavior-visual-review` for play-distance review, `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for evidence.
