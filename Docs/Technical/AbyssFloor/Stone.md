# Procedural stone

[Plan](ImplementationPlan.md) · [Floor and threshold](../../../Arts/Visions/Abyss/Environment/FloorThreshold-v1.png) · [Torch scale](../../../Arts/Visions/Abyss/FirstEncounter/AbyssHallFirstEncounter-Chibi-TorchOnly-v1.png)

From the expedition camera, read the opening first, then the narrow perimeter course, then the irregularities on individual stones. Use cool plum-grey stone in shadow. Leave amber illumination to the Torch. Avoid luminous cracks, high-contrast symbols and stark black lines in the combat field.

## Authoring

Use UE Editor Python in `GirlSavior/Tests/AuthorAbyssFloor.py` to create or rebuild only `/Game/Art/Materials/Expeditions/M_AbyssFloor`. Embed the adjacent `AbyssFloor.ush` text into a Custom expression so cooking requires no filesystem shader mapping. Use absolute world XY in centimetres, object centre and [instance inputs](Assembly.md). Disable tangent-space normals. Connect linear base colour, world normal and roughness. Leave metal, displacement, depth offset and emission at zero. Recompile, inspect links and save before editing room slots. Reload in a fresh process and verify the saved source and connections. Keep tint, wear amount and relief editable.

## Pattern and relief

- Start near 150 × 100 cm for the staggered field. Vary course offset, block tone and corner wear. Use a rounded box distance for each slab with a narrow joint, sloped bevel and flatter centre. Filter thin strokes at the current pixel footprint.
- Place a narrow row of smaller edging stones inside the wall face. Turn the band at corners, darken accumulated dirt along the wall and distinguish the inner join. Interrupt this row at a real opening with a broad sill split into a few stones. Use the same signed world tangent, absolute distance to the boundary and route seed on both sides. Suppress any centre seam.
- Mix stable spatial noise at different scales for broad dirty patches, quieter polished scuffs, broken edges, small pits and painted flecks. Derive relief from the same shapes as colour and roughness. Keep facets shallow enough for the moving Torch. Use varied roughness to distinguish smoother wear from soil. Inspect for repeating stamps, shimmer, bright specks and dark unlit exits.
- Tune these starting values from [rendered checks](Verification.md). Preserve only the original slab's silhouette. No raised geometry, extra decals, time-driven random values, scene traces or per-frame CPU work.

## Making variants

In the Content Browser open `/Game/Art/Materials/Expeditions`. Duplicate `MI_AbyssFloor`, name the copy for its intended use and enable just the overrides you want. Save and assign it to slot 0 of Floor on the target room Blueprint. The original instance inherits the approved defaults. Material mode rebuilds the parent. Bind creates the default instance if missing and migrates grid or parent slots. It refuses to overwrite a different instance. When adding a permanent variant, register its intended module in the authoring and native checks.

| Parameter group | Controls |
| --- | --- |
| 01 Stone | StoneTint, BaseRoughness, StoneSpecular, Relief, ToneVariation and BrushContrast control colour, light response, apparent depth and surface variation. |
| 02 Masonry | SlabLengthCm, SlabWidthCm, RowOffset (fraction of length), CornerRadiusCm, JointWidthCm and JointBrightness shape the main courses. |
| 03 Wear | WearAmount is the master strength. Dirt, Scuffing, Chipping and Pitting scale each effect independently. PatternOffset changes the spatial sample without changing expedition randomness. |
| 04 Edging | BorderWidthCm, BorderLengthCm, BorderBrightness, SillBrightness and ContactDarkening control the perimeter. Keep widths, pattern and sill treatment matched on adjacent modules. |

For a cleaner, smoother stone try WearAmount 0.3, Pitting 0.2 and BaseRoughness 0.65. Compare a broad slab and a narrow transition at the same Torch position. The 40 cm wall inset belongs to the kit. RoomSize and Route are custom primitive data supplied by the assembler.

## Required skills

Use `girlsavior-art-direction-and-readability` for relative contrast, `ue-master-material-authoring` for the graph, `ue-materials-rendering` for world normals and `unreal-engine-skills-for-codex:unreal-mcp` for Editor inspection and saving.
