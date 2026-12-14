# Chest recipe and surface

[Plan](ImplementationPlan.md) · [First encounter](../../../Arts/Visions/Abyss/FirstEncounter/AbyssHallFirstEncounter-v1.png) · [Neutral masonry](../../../Arts/Visions/Abyss/Environment/FloorThreshold-v1.png) · [Budget](../../GameDesign/ArtAndPerformance/AssetBudget.md)

## Shape

Match the paired closed and empty views. Use cool plum shadows, dark warm timber, broad worn bronze highlights and controlled hand-painted variation. Preserve quiet space around the lid sign. Favor silhouette and value under Torch light. Avoid glowing borders, heroine motifs, tiny floating trim and color-only distinctions.

| Family | Top and silhouette | Fittings |
| --- | --- | --- |
| [Supply](../../../Arts/Visions/Abyss/Props/SupplyCache-Prop-v1.png) | Compact barrel arch, one broad painted V | Twin bands, small diamond latch, corner shoes |
| [Expedition](../../../Arts/Visions/Abyss/Props/ExpeditionChest-Prop-v1.png) | Broad low lid, two painted Vs | Continuing bronze straps, rivets and side grips |
| [Final](../../../Arts/Visions/Abyss/Props/FinalChest-Prop-v1.png) | High pointed vault and ridge | Nested arches and large faceted diamond |
| [Sealed](../../../Arts/Visions/Abyss/Props/SealedChest-Prop-v1.png) | Clipped lid with dark diagonal straps converging on the seal | Round bronze seal, lower half of the X stays on the case |
| [Puzzle](../../../Arts/Visions/Abyss/Props/PuzzleChest-Prop-v1.png) | Stepped top and square spiral | Repeated square latch |
| [TrapTrial](../../../Arts/Visions/Abyss/Props/TrapTrialChest-Prop-v1.png) | Rounded coffer, two ochre stripes | Toothed hoops, two studs |

Build in cm, X forward, Y across, Z up. Fit the existing 65 by 100 cm footprint, rim Z 42, preserve clearance for trim and the moving lid. Use a dark hollow floor, four walls, bevels and strong planes. Body coordinates start at floor center. Lid vertices start at the hinge with X from 0 to 65. Split moving fittings at the seam. Inspect the complete sweep, especially rear corners of tall lids and the clasp at the front. Aim at 500–2,000 triangles, hard ceiling 3,000 combined, two sections total. Simplify subpixel marks into paint. Check at 720p and 1080p before adding detail.

In `Expeditions/Loot/GirlSaviorChestGeometry.h/.cpp`, implement `GirlSavior::Chest::TryBuildChest(EGirlSaviorChestStyle Style, uint32 Seed, FMesh& Body, FMesh& Lid)`. Version 1 fixes the footprint and bounds the randomized bevels, damage and trim. Vary real edge cuts or dents and secondary geometric motifs while keeping the main symbol and mechanics constant. Use local random streams. Reject unsupported styles. Each FMesh has Positions, Indices, Normals, UVs, Colors matching the [gate convention](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorAbyssDoorGeometry.h) plus a second FVector2D array LidCoords. Check winding on both triangles of sloped faces and avoid coplanar overlays.

## Surface

Generate `/Game/Art/Materials/Expeditions/Loot/M_AbyssChest` and `MI_AbyssChest` with `Tests/AuthorAbyssChest.py` and `Tests/AbyssChest.ush`. Use lit opaque shading. UV0 gives stable face coordinates in cm. UV1 gives lid-local (X,Y) in cm for paint. Linear vertex color R encodes 0 timber, 0.5 iron, 1 bronze. G is bevel highlight, B marks paintable top timber and A is a shade multiplier near 1. Custom primitive data 0 carries a bounded cosmetic offset, 1 the family number. No world-space sliding during opening.

Use warped grain, broad dusty stains, edge rub, chips, narrow scuffs, dark pits and a secondary engraved or painted pattern selected by the seed. Protect the main sign. Vary roughness and metallic independently, keep dirt matte. Expose palette and intensity controls on the parent. Compile, save, update expressions in place on reauthoring and verify source, inputs, outputs, parent and hard reference in a fresh process. See [saved asset lessons](../Lessons/CodeAndSavedAssets.md).

## Required skills

Use `girlsavior-procedural-objects` and `ue-procedural-generation` for topology, `ue-master-material-authoring` and `unreal-engine-skills-for-codex:unreal-mcp` for the surface and editor, `girlsavior-art-direction-and-readability` and `girlsavior-visual-review` for matched comparisons.
