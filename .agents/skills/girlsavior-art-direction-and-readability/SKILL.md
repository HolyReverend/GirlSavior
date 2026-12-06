---
name: girlsavior-art-direction-and-readability
description: Use when defining or reviewing GirlSavior visual direction, style consistency, or in-game readability across rooms, props, characters, enemies, lighting, effects, and interface, including silhouette, contrast, visual hierarchy, and signal color.
license: MIT
---

# GirlSavior art direction and readability

Start with what the player must recognize at a given moment and the approved references for that part of GirlSavior. Open the [visual direction](../../../Docs/GameDesign/VisualDirection.md) and its [art and performance references](../../../Docs/GameDesign/ArtAndPerformance/References.md). Use [GS-009](../../../Docs/OpenItems/GS-009-ArtDirection.md) to distinguish approved reference work from observations still awaiting a live check.

1. Name the player question and the distance and conditions at which it matters. For example, can the player identify a threat, find the safe passage, or tell that a device is ready from the gameplay camera? State which part of the frame should answer first.
2. Match a concrete project reference. Identify which features carry the intended style, such as large forms, painted surface detail, local light, or a prop tied to a heroine's world. Carry those decisions across related assets and views. Give each area's distinctive details room to read. For storytelling props or room themes, trace the motif to a fact in the owning heroine or Abyss design and name the inference it should support. Use approval status from the owning document or card when a detail could settle unresolved lore. [Abyss lore](../../../Docs/OpenItems/GS-002-AbyssAndShelterLore.md)
3. Compare subjects and states by silhouette, pose, and light-dark contrast at the shipped scale. Put fine detail where it supports recognition and quiet it behind important cues. Give a reserved signal color one consistent meaning and reinforce important state with shape, pattern, placement, motion, or a label as appropriate.
4. Compare the same problem under the relevant lighting and camera, then in motion with foreground overlap, HUD, and effects. In the Abyss start with the base Torch and expedition camera. Compare a quiet approach with the representative pressure case and verify that the signal still works without hue. Change one competing layer at a time when diagnosing what hides it.
5. Record the reference, the cue, what obscured it, and a check the next iteration can repeat. Use [visual review](../girlsavior-visual-review/SKILL.md) to judge a specific concept or live before-and-after. Route asset edits through the relevant [Blender](../../../Codex/BlenderSkills.md) or [Unreal](../../../Codex/UnrealSkills.md#gameplay-visual-review) workflow.

**Example.** If the ready exit in an Abyss room is hard to spot, compare the exit's ready and unavailable states from the same approach under the base Torch. Check where its outline meets background stone, whether bright effects compete with it, and whether the two states remain distinguishable without hue. Try making the existing landmark and state cue clearer in the local composition. Compare again during the actual extraction approach. [Room presentation](../../../Docs/GameDesign/Mechanics/Expeditions/AbyssRoomDesign.md)

Use [level design](../level-design/SKILL.md) for route geometry and sightlines, [combat feel](../girlsavior-combat-feel/SKILL.md) for timing and meaning of enemy warnings, and [UI design](../gamedev-ui-designer/SKILL.md) for a screen's layout and visual states.

Adapted for GirlSavior from [GameStack art-direction-and-readability](https://github.com/rondorkerin/gamestack/tree/main/plugins/gamestack/skills/art-direction-and-readability). [MIT notice](LICENSE.txt)
