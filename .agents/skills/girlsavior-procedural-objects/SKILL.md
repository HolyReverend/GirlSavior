---
name: girlsavior-procedural-objects
description: Create or refine procedural GirlSavior props and interactive puzzle assemblies in Unreal Engine from concepts or parameters. Use for generated geometry, seeded wear and ornament, material instances, motion and action feedback on objects such as a сундук, дверь or колонна. Exclude placement alone, route generation, finished mesh imports and concept art alone.
---

# Procedural objects in GirlSavior

Start with [project routing](../../../AGENTS.md), [implementation rules](../../../Docs/Technical/ImplementationRules.md) and [Unreal skills](../../../Codex/UnrealSkills.md). The primary assigns implementation to unreal-procedural-objects. When working as that agent, execute the assignment yourself. For a design discussion or a request without delegation, apply this guide directly.

## Establish the contract

- Identify the owning mechanic, relevant open items, concept, target camera, dimensions in cm, local axes, pivot, readable states, and approved output paths. Inspect the existing actor, Blueprint overrides, saved instances, collision, interaction anchor, navigation and save logic. Distinguish visual evidence from approved gameplay rules.
- Check the [presentation lessons](../../../Docs/Technical/Lessons/PresentationAndSelection.md#procedural-stone-bevels), [asset budget](../../../Docs/GameDesign/ArtAndPerformance/AssetBudget.md) and existing recipes for the same object family. For interactive props follow the [object pipeline](../../../Docs/Pipelines/InteractiveObjects.md). Reuse proven parts and shaders while checking each new binding against the rules below.
- Decide whether the user wants a disposable trial, an editor generator producing reusable assets, or a runtime object. Keep experiments opt-in and reversible. Isolate captures and saves, preserve existing maps and state, and document any necessary shared build edits. Never make normal launch depend on temporary files.

## Match the concept at play distance

Open the actual object images, including alternative poses and outcomes. For the Abyss start from [Deep Masonry](../../../Arts/Visions/Abyss/Walls/01-DeepMasonry-v1.png) and the [Torch-only hall](../../../Arts/Visions/Abyss/FirstEncounter/AbyssHallFirstEncounter-Chibi-TorchOnly-v1.png). Compare the relevant [puzzle views](../../../Arts/Visions/Abyss/Puzzles/README.md) or prop sheet against that base. A brighter illustration may explain construction. Keep the room lighting and Torch range governed by gameplay.

Use [art direction](../girlsavior-art-direction-and-readability/SKILL.md) to identify the silhouette, proportions, openings, material breaks, signature motif and pose that convey the idea. Decide what the player must recognize first from the isometric camera. Compare the blockout and finished view against those features. Preserve negative space between moving parts and leave quiet surfaces around clues. Spend geometry on contours, bevel highlights and readable relief. Enlarge an essential tiny mark or simplify it into a broader pattern. Remove detail that only adds shimmer.

## Choose the smallest suitable representation

| Need | Start with | Check |
| --- | --- | --- |
| Standard parts at variable transforms | Static mesh components, ISM for many identical copies sharing settings | Group by moving parent, mesh, material and collision policy. Compare against simpler components at actual counts. |
| Fixed prop assembled once, used many times | Editor Geometry Script or modeling tools, bake approved parts to Static Mesh assets | Preserve pivots, UVs, slots, collision and LODs. Verify after reload and cook. |
| Direct triangle control or a quick parameter study | UProceduralMeshComponent, grouped sections per material | Check plugin and module availability for the target. Measure generation, section count and collision cost. |
| Boolean cuts, deformation or topology editing | UDynamicMesh and UDynamicMeshComponent with Geometry Script where supported | Check each operation against installed headers and runtime availability. Avoid editor-only rebuild events in packaged logic. |

Use ue-procedural-generation for engine details and PCG placement. Apply the relevant mesh, material, collision, C++ and testing routes from the project guide. See the [hinged chest and buffer checks](references/expedition-chest.md) for mesh generation or a Three.js comparison.

## Construct and integrate

1. Describe the recipe with bounded parameters, named units and a stable cosmetic seed. Separate pure geometry calculation from component creation. Reject invalid sizes, clamp bevels below half the smallest span, and test minimum, typical and maximum values. Keep a reproducible version when persistence depends on the recipe.
2. Block out the silhouette first. Build in parent-local coordinates, usually X forward, Y right, Z up. Put each independently moving part under its actual hinge or pivot. Test motion at both limits and in between before detailing. Rotate the parent for rigid motion instead of rebuilding triangles every frame.
3. Choose [geometry techniques](references/surface-detail.md#shape-and-highlights) by the visible problem. Shape rounded profiles with cubic Hermite curves and redistribute samples to favour tight bends. Sweep smooth tubes for handles, loops or curls, varying the radius where the concept tapers. For **Smooth Shading** use analytical normals on known profiles and area- and angle-weighted normals on bevelled panels. Preserve sharp teeth and chips. Check both triangles of each quad, outward corner normals, closing seams, openings and moving highlights.
4. Create and register components on the game thread with a valid owner. Attach before registration. Keep retained UObject references GC-safe. Rebuild only owned parts, reuse or destroy previous outputs, clear obsolete sections and cancel pending work on teardown. Check repeated construction, undo and world changes. Publish the replacement only when valid. Keep an existing visual fallback on failure.
5. Preserve the authoritative actor and its interaction, save IDs, objective predicates, rewards and state transitions. Drive presentation from its state, including silent restore. Disable collision and navigation on cosmetic geometry. Use separate simple collision for physical blockers and verify traces, clearance and navigation through moving states. Never hide unrelated components or cues.

## Give each copy a consistent finish

- Derive independent cosmetic streams from stable run or asset identity, object anchor and part. Keep layout, puzzle choices, motion rules and rewards independent. Generate once per recipe. A reload or reordered build must reproduce the same object.
- Vary **both relief and surface pattern** within the concept's motif family. Introduce controlled asymmetry in decorative parts. Protect signs, intentional cracks, clue counts, contact edges, pivots and clearance from the randomizer.
- Use [surface masks](references/surface-detail.md#wear-and-contact) to carry the generator's knowledge of exposed edges, recesses and fixed contacts into wear, subtle contact darkening and roughness. Keep real chips where they break the outline. For shallow relief or crisp symbols, evaluate [procedural bump mapping and signed distance fields](references/surface-detail.md#relief-and-symbols) under a moving Torch. Choose only techniques that improve the intended view.
- **Bind a Material Instance to every mesh slot and procedural section, including overlays and effects. Never bind a base Material directly.** Reuse or create an editable `MI_*` asset (Material Instance Constant) under the intended `M_*` parent, even for inherited defaults. Preserve artist overrides on regeneration. Share the instance for fixed finishes. For changing parameters create a Dynamic Material Instance (MID) from that asset once per independently animated group, retain it on the owning component and reuse it.
- Check the actual slot after binding, rebuild and reload. Verify the instance class, expected asset or MID parent chain and parameter response. A matching appearance or a non-null material interface can hide a direct parent assignment. Reject missing, default or direct base bindings before publishing. See [instance and shader checks](references/abyss-objects.md#material-bindings).

## Show what each action did

For interactive objects, map each action to the confirmed outcome, first visible response, settled state and next available action. Give blocked attempts, progress, mistakes, retry readiness and success distinct responses where applicable. Use [game feel](../girlsavior-game-feel-and-juice/SKILL.md) and the [key, footprints and mimic examples](references/abyss-objects.md#action-feedback) when shaping the response.

Respond immediately on the object. Use a readable pose, direction or fill with a soft rise, clear peak and eased settle. Keep Abyss effects local, with restrained light and a contrasting edge. Avoid neon saturation, abrupt flashes and broad bloom. Reinforce with a short sound at the physical event where appropriate. Preserve meaning without hue, sound or decorative motion.

Drive cues from gameplay time and actual progress. Keep independent actions interruptible without restarting unrelated reactions. Respect the mechanic's input and retry windows. Move the prompt and interaction point with the visible object. Restore the stable pose silently, without replaying one-shots. Stop updates at rest and retire transient effects on reset, replacement or teardown.

## Prove the result

- Build the intended target. Compare repeated generation with the same seed, changed seed, transformed parents and repeated activation. Check bounds, face orientation, seams, missing materials, orphan components and collision. Record generation time, triangles, sections, components and frame cost at representative counts when assessing production use.
- Compare two or more cosmetic seeds with gameplay fixed. Verify visible differences in wear and motifs and unchanged clues and interaction. For [detail comparisons](references/surface-detail.md#decide-what-to-keep) lock the seed and change one technique at a time. Check the densest variant and overlapping effects against the applicable budget. [Practical checks](references/abyss-objects.md#cost-and-camera)
- Wait for shader readiness in the capture tool. Frame the full motion at fixed exposure. Compare before, peak and settled views in play under the base Torch, including backlight, close glare, hero overlap and HUD. Use [visual review](../girlsavior-visual-review/SKILL.md) to compare against the concept and repeat the same shot after corrections. Keep studio and gameplay conclusions separate.
- After the first gameplay review, take a [second look at small details](references/surface-detail.md#second-pass-under-the-torch) on rounded hardware, reflective trim and worn surfaces. Inspect a close view under two Torch positions even when the silhouette passed. Check the contour, travelling highlight and pattern separately, then return to the isometric view in motion. If the user marked a defect, repeat that exact view and check similar parts for the same cause.
- Exercise the real gameplay entry point, blocked and available states, action, repeat action and restoration where applicable. Existing tests run without the generator establish only baseline behavior. For integrated changes follow the project's QA handoff and packaged checks. Editor-only experiments cannot establish packaged support.
- Return changed paths, activation and removal steps, recipe parameters, captures, measurements, test scope and remaining gaps. Flag missing evidence explicitly. The primary owns integration, acceptance and work reports.
