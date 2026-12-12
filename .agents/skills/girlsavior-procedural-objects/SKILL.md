---
name: girlsavior-procedural-objects
description: Create or refine a single procedural GirlSavior object in Unreal Engine from a concept or parameters, including C++ mesh generation, Geometry Script, modular construction, moving parts, materials and gameplay integration. Use for сундук, дверь, колонна or other props when generating their form. Exclude placement alone, route generation, importing finished meshes and concept art alone.
---

# Procedural objects in GirlSavior

Start with [project routing](../../../AGENTS.md), [implementation rules](../../../Docs/Technical/ImplementationRules.md) and [Unreal skills](../../../Codex/UnrealSkills.md). The primary assigns implementation to unreal-procedural-objects. When working as that agent, execute the assignment yourself. For a design discussion or a request without delegation, apply this guide directly.

## Establish the contract

- Identify the owning mechanic, relevant open items, concept, target camera, dimensions in cm, local axes, pivot, readable states, and approved output paths. Inspect the existing actor, Blueprint overrides, saved instances, collision, interaction anchor, navigation and save logic. Distinguish visual evidence from approved gameplay rules.
- Read [art direction](../girlsavior-art-direction-and-readability/SKILL.md) and [asset budget](../../../Docs/GameDesign/ArtAndPerformance/AssetBudget.md). Record the silhouette, proportions, material breaks and one distinguishing cue that must survive at play distance. Use the [worked example and API notes](references/expedition-chest.md) for mesh generation or a Three.js comparison.
- Decide whether the user wants a disposable trial, an editor generator producing reusable assets, or a runtime object. Keep experiments opt-in and reversible. Isolate captures and saves, preserve existing maps and state, and document any necessary shared build edits. Never make normal launch depend on temporary files.

## Choose the smallest suitable representation

| Need | Start with | Check |
| --- | --- | --- |
| Standard parts at variable transforms | Static mesh components, ISM for many identical copies sharing settings | Group by moving parent, mesh, material and collision policy. Compare against simpler components at actual counts. |
| Fixed prop assembled once, used many times | Editor Geometry Script or modeling tools, bake approved parts to Static Mesh assets | Preserve pivots, UVs, slots, collision and LODs. Verify after reload and cook. |
| Direct triangle control or a quick parameter study | UProceduralMeshComponent, grouped sections per material | Check plugin and module availability for the target. Measure generation, section count and collision cost. |
| Boolean cuts, deformation or topology editing | UDynamicMesh and UDynamicMeshComponent with Geometry Script where supported | Check each operation against installed headers and runtime availability. Avoid editor-only rebuild events in packaged logic. |

Use ue-procedural-generation for engine details and PCG placement. Apply the relevant mesh, material, collision, C++ and testing routes from the project guide. Keep layout seeds and reward RNG independent from cosmetic variation.

## Construct and integrate

1. Describe the recipe with bounded parameters, named units and a stable cosmetic seed. Separate pure geometry calculation from component creation. Reject invalid sizes, clamp bevels below half the smallest span, and test minimum, typical and maximum values. Keep a reproducible version when persistence depends on the recipe.
2. Block out the silhouette first. Build in parent-local coordinates, usually X forward, Y right, Z up. Put each independently moving part under its actual hinge or pivot. Test motion at both limits and in between before detailing. Rotate the parent for rigid motion instead of rebuilding triangles every frame.
3. Generate surfaces by material and validate buffers as described in the reference. Give large edges real bevels. Use painted textures, vertex masks or material parameters for grain, wear and small variations. Ensure the shader actually consumes the attributes. Control metallic and roughness separately from tint. Prefer broad value differences to emissive outlines or gameplay signal colors.
4. Create and register components on the game thread with a valid owner. Attach before registration. Keep retained UObject references GC-safe. Rebuild only owned parts, reuse or destroy previous outputs, clear obsolete sections and cancel pending work on teardown. Check repeated construction, undo and world changes. Publish the replacement only when valid. Keep an existing visual fallback on failure.
5. Preserve the authoritative actor and its interaction, save IDs, objective predicates, rewards and state transitions. Drive presentation from its state, including silent restore. Disable collision and navigation on cosmetic geometry. Use separate simple collision for physical blockers and verify traces, clearance and navigation through moving states. Never hide unrelated components or cues.

## Prove the result

- Build the intended target. Compare repeated generation with the same seed, changed seed, transformed parents and repeated activation. Check bounds, face orientation, seams, missing materials, orphan components and collision. Record generation time, triangles, sections, components and frame cost at representative counts when assessing production use.
- Capture matched views with fixed exposure and room for the full motion. Then check actual play distance, base Torch in the Abyss, occlusion, HUD, motion and state recognition without relying on hue. Use [visual review](../girlsavior-visual-review/SKILL.md). Keep studio and gameplay conclusions separate.
- Exercise the real gameplay entry point, blocked and available states, action, repeat action and restoration where applicable. Existing tests run without the generator establish only baseline behavior. For integrated changes follow the project's QA handoff and packaged checks. Editor-only experiments cannot establish packaged support.
- Return changed paths, activation and removal steps, recipe parameters, captures, measurements, test scope and remaining gaps. Flag missing evidence explicitly. The primary owns integration, acceptance and work reports.
