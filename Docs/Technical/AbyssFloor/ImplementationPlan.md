# Step 43 · Procedural Abyss floor

[Roadmap](../Roadmap/PlayableBaseline.md#step-43) · [Execution](Execution.md) · [GS-009](../../OpenItems/GS-009-ArtDirection.md)

Make the walkable route and retreat readable under the base Torch. Follow the [room concept](../../GameDesign/Mechanics/Expeditions/AbyssRoomDesign.md#как-выглядит-комната), [combat value hierarchy](../../GameDesign/ArtAndPerformance/SceneArtDirection.md#пространства) and [shared threshold](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomConnections.md#общая-геометрия) checked 13 December 2026. The player's decision on that date specifies procedural material only, randomized wear, automatic wall treatment and apparent depth from the isometric view.

UE 5.9 Release currently draws WorldGridMaterial on the existing Floor slab. Keep that slab, its transform and gameplay intact. The saved module supplies the material. The [runtime assembler](../RuntimeExpeditionGeneration/ImplementationPlan.md) supplies the actual perimeter and connected sides once on spawn. The shader handles the visible variation. Leave wall art, moving inserts, authored test maps, trap tiles, lighting, navigation, route selection and serialization outside this pass.

## Delivery order

1. [Art and shader](Stone.md). Build the opaque lit graph from versioned source and save it. Check its output connections and parameter defaults before binding modules.
2. [Module authoring and runtime](Assembly.md). Save slot zero on compatible modules and verify the references after restart. Bind room data on real placements. Build the Editor and check rotated openings, sizes, seed repeatability, caps, gameplay and trap exclusions before packaging.
3. [Playable verification](Verification.md). Exercise generated and fixed routes in rendered PIE and cooked Win64 Development. Inspect the same Torch approach and check the warning overlap. Resolve blocking discrepancies and repeat affected checks. Record actual coverage, independent review and player verdict separately.

Acceptance requires stable, varied stone with readable relief, one continuous threshold at each real join, uninterrupted trim at solid walls, unchanged travel and clear retreat under attack. See the [player verdict](Execution.md#player-acceptance-and-variants).

## Required skills

- `girlsavior-art-direction-and-readability` and `girlsavior-visual-review` for reference matching and gameplay acceptance.
- `ue-master-material-authoring`, `ue-materials-rendering` and `unreal-engine-skills-for-codex:unreal-mcp` for the shader, editor authoring and component binding.
- `girlsavior-expedition-world-assembly` and `girlsavior-expedition-content-validation` for actual room joins and saved catalogs.
- `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for automation, rendered checks and the cooked build.
