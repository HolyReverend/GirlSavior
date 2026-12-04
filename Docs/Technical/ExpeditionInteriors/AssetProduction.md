# Expedition interior asset production

Proposed pilot pipeline. Catalog size, example dimensions and preset names are starting points. [Interior design](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomInteriors.md) owns placement and gameplay constraints. [Runtime integration](RuntimeIntegration.md) owns loading and placement.

## Source and release ownership

| Stage | Responsibility | Output |
| --- | --- | --- |
| Blender | Change mesh shape: curves, profiles, repeat geometry or controlled wear. Examples include vessels, ropes, rolls, carved benches and reliefs. | Editable source, a fixed set of meshes, material maps where needed and optional simple collision. |
| Unreal Editor | Compose or resize assemblies of approved parts, such as niche panels, housings, repeated cladding and prop groups. Bake selected variants to Static Mesh when justified. | Saved meshes and materials, group definitions and validated catalog entries. |
| Expedition launch | Choose and transform approved assets in a completed room. | A fixed placement plan for the outing. |

Keep one editable geometry source per shape. Revise Blender geometry in Blender and reimport it. Edit group membership and placement in Unreal. A family shares purpose, dimensions and attachment conventions. A composition recipe combines family variants into a group with required and optional parts.

## Family brief

Before modeling, the designer and agent agree on the following information. Inspect the result in the tightest compatible room placement under the base Torch.

| Record | Mooring ring example |
| --- | --- |
| Read from gameplay camera | A heavy, open wall fitting. Color and lighting avoid suggesting interaction. |
| Mount, origin, orientation and bounds | Origin at the center of the wall-contact plane, facing out. Bounds in centimeters include protruding bolts. |
| Generator inputs | Two approved diameters, metal cross-section, plate profile and surface wear that preserves fit. Record input name, unit, default, range and dependencies. |
| Allowed runtime changes | Approved mesh and finish at the wall mount. Scale is 1.0 and orientation comes from the mount. Apply small rotation or scale variation only where authorized by design. |
| Release limits | Bounds, collision class, material slots, triangle budget and legal zones, confirmed against import and room budget. |

Use 2–3 geometrically distinct variants per family for the pilot. Use material variants for patina, hue and light wear that share a silhouette. Release variants that read from the camera, fit another group or fill a needed size. The designer accepts scale, readability and combinations. The generator owner supplies editable sources, presets, exports and a report with measured bounds, triangles, slots and findings. The Unreal author validates imports and admits passing variants. Stage previews and new outputs outside the published release. Keep the last accepted release when a candidate fails.

## Blender workflow

1. In Blender 5.3, make a representative asset at game scale. Establish placement bounds, orientation, support point and named mounts where parts join. Use the base for floor props and the wall contact for panels. Save sources under the matching props or environment category. [Source files and library](../../../Codex/Blender.md#source-files-and-library)
2. Expose dimensions, proportions, repeat counts and controlled wear in Geometry Nodes. For coils, expose outer diameter, rope thickness, turn count and free-end position. The curve sets the lay and its profile sets rope thickness. Keep both curve ends inside bounds and clear of neighboring turns. For seeded wear, use a production seed and stable part ID so reordering other parts preserves the result. [Modifier interface](https://docs.blender.org/manual/en/5.0/modeling/modifiers/geometry_nodes.html) · [Random Value](https://docs.blender.org/manual/en/5.3/modeling/geometry_nodes/utilities/random_value.html)
3. Record each preset's name, stable variant ID and explicit inputs. If using Python for batch export, validate each preset, make a separate evaluated export copy and record inputs and results. To reproduce a release, pin the .blend source, presets, generator, application and dependency versions. A single-variant run leaves the other outputs intact.
4. Inspect the representative mesh and allowed parameter extremes, then check every released mesh. Preserve origin, UVs, normals and slot order after applying modifiers. Bake or provide required maps. Check dimensions, degenerate geometry, intersections, loose parts, z-fighting, visible seams, triangle count and textures. Evaluate intentionally suspended parts in their assembly. [Blender asset QA](../../../.agents/skills/blender-asset-qa/SKILL.md)
5. Start with one FBX per variant using a saved static-mesh preset. Use UCX simple collision if confirmed on an imported sample. Verify centimeters, axes, origin, slots and collision in Unreal. Confirm reimporting the sample retains references and settings before releasing the batch. [Unreal handoff](../../../Codex/Blender.md#unreal-handoff) · [FBX static meshes](https://dev.epicgames.com/documentation/unreal-engine/fbx-static-mesh-pipeline-in-unreal-engine)

## Unreal Editor workflow

1. Assemble a niche back panel, side trims and header from existing parts. Use width, depth, trim profile, header type and finish as inputs. Fit whole sections and fill remaining width with approved infill. Measure relative to the niche and preserve mount and wall plane. Reject open seams, parts protruding into paths and wrong orientations.
2. Provide an Editor Utility Blueprint or editor script. Preview at the selected mount and report bounds and component count. Save validated variants and their parts and parameters. Use Geometry Scripting in the editor when changing and saving mesh geometry. Verify the needed operations on a sample in the project build. For groups of existing meshes, a list of mesh, local transform and material suffices. [Geometry Scripting](https://dev.epicgames.com/documentation/unreal-engine/geometry-scripting-users-guide-in-unreal-engine)
3. Keep modular groups when parts are reused or enabled separately. Bake a static mesh when parts always appear together and measurements justify merging. Recheck bounds, materials, collision and culling. Consider instancing repeated meshes with shared material, collision and shadow settings. Per Instance Custom Data can vary tint where the material supports it. [Instanced Static Mesh Component](https://dev.epicgames.com/documentation/unreal-engine/instanced-static-mesh-component-in-unreal-engine)
4. Verify small and large niches in the gameplay hall. Inspect the stone seam and each allowed entry. Walk the near wall and check that the variant preserves visibility of the hero and warnings. Bind approved finishes to shared theme materials. Keep dust, water and sand effects separate with bounds, removal priority and cost limits.

The pilot uses approved groups, saved meshes and catalog records. Editor PCG is an option for previewing a larger placement set later. Apply the same compatibility and selection rules in preview and at launch. [Data configuration](../../../Codex/DataDriven.md) · [Asset names and paths](../../../Codex/ProjectLayout.md)

| Example | Pilot presets and acceptance |
| --- | --- |
| Blender rope coil | Compact: 32 cm outer diameter, 3 cm rope, three turns. Wide: 46 cm, 4 cm rope, four turns. The turn spacing and bounds include the free end. Read the silhouette from above and place the origin below the coil at its support center. Wear preserves the fit. |
| Unreal niche panel | Two 20 cm side trims and 40 cm sections fit 120 cm with two sections or 160 cm with three. At 140 cm the preview reports the missing 20 cm infill and blocks release until a suitable part exists. A 16 cm deep niche fits the 12 cm panel only. The overlay increases depth to 18 cm. Publish the compatible preset sizes. |

## Catalog contract

| Entry | Required data |
| --- | --- |
| Family and variant | Stable family and variant IDs, release version, mesh and approved material references, mount type, local bounds in centimeters, orientation, allowed zones and rotation. Record effect bounds. |
| Gameplay properties | Simple collision and its bounds, effects on movement, visibility and projectiles. Link each interactive variant to its owning gameplay mechanic. [Protected space and decor](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomInteriors.md#из-чего-состоит-комната) |
| Cost | Instance, triangle and slot counts. Include nested parts in group counts and record light and effect counts and profile limits. Filter by those values and measure actual frame cost. [Asset budget](../../GameDesign/ArtAndPerformance/AssetBudget.md) · [Scene budget](../../GameDesign/ArtAndPerformance/SceneBudget.md) |
| Composition recipe | Purpose and focal prop, compatible themes and zones, local placement, required and optional parts, approved variants and weights, bounds across legal transforms, visual repeat markers and part-removal order. |
| Source record | Source path, generator version, preset, production seed and QA results. Keep editable sources for reproduction. Ship ready references and placement rules. |

Verify reference completeness, material compatibility and Win64 Development loading of meshes, materials and effects before admission. Preserve variant IDs on compatible reimport. A change to mount, bounds, collision or a silhouette used by the recipe requires a revised or new variant and revalidation of dependent recipes. Persist the variant ID independent of filename, row order and export time. [Expedition content validation](../../../.agents/skills/girlsavior-expedition-content-validation/SKILL.md)

## Required skills

- **blender-geometry-nodes**, **blender-export-pipelines** and **blender-asset-qa** for generating, checking and exporting the mesh family.
- **ue-importing-content** and **girlsavior-expedition-content-validation** for Unreal import and catalog admission.
- **ue-editor-tools** for an editor utility or **ue-procedural-generation** for an editor PCG preview, if used.
