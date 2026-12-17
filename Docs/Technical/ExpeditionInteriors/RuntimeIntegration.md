# Expedition interior runtime integration

For future integration with same-world expeditions, use the room-readiness and transition boundaries in [Seamless expedition transitions](../SeamlessExpeditions/ImplementationPlan.md).

Proposed pilot for [room interiors](../Roadmap/RoomInteriors.md#step-112). Start with approved variants from [asset production](AssetProduction.md). Use the [design rules for composition, retries and fallback](../../GameDesign/Mechanics/Expeditions/Interiors/Placement.md#как-выбирается-и-собирается-оформление) and the [open interior pilot checks](../../OpenItems/GS-040-ExpeditionRoomInteriors.md).

## Launch and placement

1. Start with the authored hall in the pilot. In assembled routes, take the room template, instance ID, rotation, connected openings and entry side from the route builder. Take reserved volumes and functional-object placements from the encounter. Route and encounter systems own any changes to those inputs.
2. Use static instances, shared materials and simple collision in supported prop pockets. Group repeat meshes into instances where appropriate. Separate actors handle interactives and the few effects that require them. Apply the [shared style probability and minimum separation](../../GameDesign/Mechanics/Expeditions/Interiors/Placement.md#шанс-стилизации) before weighting eligible themes and recipes. Reserve fixed scenes first, check shortest room distances including shortcuts, and validate the final plan. Recipe retries must never reroll the style decision or relax separation. Evaluate fit, orientation and scale in room-local coordinates before the weighted draw, so the same recipe can work at every allowed room rotation. If a selected mesh fails the final group fit, try a smaller approved variant of that part before omitting an optional part or retrying the recipe.
3. Prepare the selected meshes, materials and effects. On a short authored route, measured budget may allow preparing the selected set at launch. Complete placement before the room can appear, including through an open door from its neighbor. If loading fails, apply the design's optional-part or required-composition fallback. The fallback keeps the resident stone shell, any columns already selected in [step 111](../Roadmap/RoomInteriors.md#step-111) and required gameplay objects.
4. Commit the actual plan by first visibility. Record recipe, placement point, variant ID, material, position, rotation and scale for each placed element. The production seed reproduces the mesh. Use the [design's plan inputs and history rules](../../GameDesign/Mechanics/Expeditions/Interiors/Placement.md#разнообразие-и-воспроизведение) for expedition replay.

## Pilot example

Build two wall-mounted mooring rings in Blender: 42 × 20 × 48 cm and 54 × 25 × 62 cm, width × depth × height including the plate. Use the same mount. Publish coils separately for reuse. In Unreal, compose the wall ring, bollard and optional coil in the west pocket and check the water effect there. [Liora's quay](../../GameDesign/Mechanics/Expeditions/Interiors/Examples.md#1-грозовой-причал-лиоры--seed-1042)

A free volume of 50 × 28 × 58 cm admits only the small ring. Mount it on its attachment axis and choose a theme-compatible finish. Place the coil if its space is free. If neither ring fits, try the next recipe with its own focal prop. Re-entry preserves the selected ring and finish.

## Production acceptance

- Rebuild from identical source, versions, preset and production seed. Confirm variant IDs, topology, bounds, mounts and material slots. Export timestamps may differ. Releasing one family creates no duplicate published assets.
- Check every released mesh. Compare the representative and extreme variants under the base Torch from the gameplay camera. Verify panel joints, supports and clear passages at the supported niche sizes.
- Use both ring variants in valid mounts. Reduce free space and verify size filtering before selection, omission of optional parts, replacement after a required part fails and safe room fallback.
- In Win64 Development, repeat the same seed and inputs. Verify resources load, re-entry keeps the placed plan, and encounters and rewards match their original inputs. Simulate failure to load a required decor mesh and inspect the prepared fallback through an open door from the neighboring room. [Interior playtest and budget](../../GameDesign/Mechanics/Expeditions/Interiors/Validation.md#критерии-приёмки)

Expand the catalog after the ring and coil workflow in Blender, niche panel authoring in Unreal and one integrated quay recipe pass. [GS-040](../../OpenItems/GS-040-ExpeditionRoomInteriors.md)

## Required skills

- **girlsavior-expedition-world-assembly** for room readiness, local transforms and active door views.
- **girlsavior-expedition-content-validation** for published assets, actual saved references and Win64 selection checks.
