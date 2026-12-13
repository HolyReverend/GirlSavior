# Step 45 · Abyss doors and gates

From either room the player should see what blocks the way and when the floor becomes a continuous route. [Roadmap](../Roadmap/PlayableBaseline.md#step-45) · [Insert rules](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomConnections.md#что-ставится-в-проём) · [Abyss design](../../GameDesign/Mechanics/Expeditions/AbyssRoomDesign.md) · [Torch](../../GameDesign/Mechanics/Lighting/Lighting.md#стены-препятствия-и-высота) · [Execution](Execution.md)

Checked 13 December 2026 against UE 5.9 Release, [architecture](../Architecture.md), [generated rooms](../../Pipelines/GeneratedRoomAssets.md), [interactive objects](../../Pipelines/InteractiveObjects.md) and the user's request for procedural geometry, materials and varied wear. Step 44 provides stone arches, caps and a disappearing cube. Replace that cube on generated Gate connections, including objective and puzzle gates. Keep the existing arch for free links and the wall for unused sockets. Fixed maps provide a comparison. No changes to route generation, unlocking conditions, save version, lighting model, Blender assets, maps or puzzle props.

## Delivery order

1. Survey the current insert, camera, saved standard and [references and envelope](Recipe.md). Require a motion that fits the reserve and a distinct cue at play distance.
2. Build the [mesh](Recipe.md) and [material](Surface.md) against the shared vertex contract. Check repeatability, bounds and shading. Save the compiled graph before binding its instance.
3. [Install and animate](Integration.md) on the shared door. Build Editor, reopen the saved catalogs and run the [native checks](Verification.md). Require correct fallback, both endpoints, interrupted motion and no gameplay change before gameplay QA.
4. [Compare in play](Verification.md) from both sides with the Torch, verify unlock, retreat, shots, pursuit and restart, review rendered and cooked evidence. Fix and repeat affected checks. Record gaps and the player's verdict separately.

Acceptance requires readable paired leaves and open floor, varied geometry and material patterns, stable decoration on Continue, full clearance, closed-side darkness and unchanged movement, combat and restoration. Keep the step pending until player acceptance. Then update the baseline and follow [test build cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance).

## Required skills

Use `stage-orchestrator` for ownership, `girlsavior-procedural-objects` for the gate, `girlsavior-expedition-world-assembly` for joins, `ue-master-material-authoring` for the shader, `girlsavior-art-direction-and-readability` and `girlsavior-visual-review` for the comparison, `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for verification.
