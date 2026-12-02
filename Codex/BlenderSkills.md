# Blender skill routing

Start with `blender-core` for live MCP and background Blender. Open the skill closest to the work and add another when the task crosses into its area. Confirm Blender 5.3, the GirlSavior project root, and the target scene before working. Check the Blender 5.3 API and operator settings when a helper was written for 5.2. [Blender pipeline](Blender.md)

Use the linked project copies and their scripts whenever a personal skill has the same name. The repository copies are pinned so GirlSavior uses the same helpers across workstations. [EL4CTEO 1.4.0 source](https://github.com/EL4CTEO/blender-skills/tree/e21818b3bc3a27aba73f516722ddc95d82f18854) · [MIT license](../.agents/skills/BlenderSkills.LICENSE.txt)

## Modeling and appearance

| Task | Skill |
| --- | --- |
| Block out or sculpt an organic character or enemy mesh | `blender-sculpting` |
| Build a low-poly mesh, refine edge loops for deformation, unwrap UVs, or measure texel density | [blender-retopology-uv](../.agents/skills/blender-retopology-uv/SKILL.md) |
| Build hard-surface props, set up reusable scenes, or reduce mesh and material cost | `blender-hardsurface-modeling`, `blender-scene-setup`, or `blender-game-optimization` |
| Build room modules or landscape pieces, check grid, origins, seams, or texel density | [blender-environment-kits](../.agents/skills/blender-environment-kits/SKILL.md) |
| Set up paint-like or physically based materials and bake maps | `blender-pbr-materials` or `blender-texture-baking` |
| Prototype toon lighting, color bands, or outlines for chibi characters and enemies | [blender-stylized-npr](../.agents/skills/blender-stylized-npr/SKILL.md) |

Use the [game-ready modeling checks](Blender.md#game-ready-modeling) for reference comparison, topology, and the first representative prop or module. Treat the Blender toon preview as a look reference and verify the Unreal material in the game.

## Rigging, animation and delivery

| Task | Skill |
| --- | --- |
| Fit a rig, assign weights, prepare deform bones, or check a skeleton in stressed poses | [blender-character-rigging](../.agents/skills/blender-character-rigging/SKILL.md) |
| Author or bake an Action, check loops, or prepare root motion | `blender-animation` |
| Check changed meshes, weights, UVs and textures before export or delivery | [blender-asset-qa](../.agents/skills/blender-asset-qa/SKILL.md) |
| Export a static mesh, skeletal mesh, or animation clip | [blender-export-pipelines](../.agents/skills/blender-export-pipelines/SKILL.md) |
| Import or reimport into Unreal and check authored settings in the editor | [Unreal content and import skills](UnrealSkills.md#content-assets) |

Choose the intended Unreal Skeleton before building a production rig. Check whether to reuse it, retarget with IK Rig, or create a skeleton for a different body plan. Run asset QA on changed geometry and review it from several angles before delivery. Apply the [Unreal handoff checks](Blender.md#unreal-handoff) to every exported mesh or clip.
