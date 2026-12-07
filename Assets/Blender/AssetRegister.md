# Blender asset register

This register is the source of truth for Blender asset readiness. Add a row when an asset intended for the game has a saved source. Keep one row per asset that will be integrated independently. Keep alternate source files in that row until a version is selected for handoff. Link the specific `.blend` file and its intended use.

| Status | Meaning |
| --- | --- |
| **В процессе** | Default for new work and any changed candidate whose handoff has yet to be verified. Keep it out of roadmap integration work. |
| **Готов к интеграции** | A specific source revision has passed the applicable Blender checks, and its export can be reproduced from the recorded inputs. Use a versioned filename or a Git revision to identify the source. Link the check or handoff evidence. The asset is eligible for roadmap integration. |

Update the row when saving a new handoff candidate or changing the candidate already listed. Return the changed candidate to **В процессе** until its relevant checks pass again. Use the existing [Blender pipeline](../../Codex/Blender.md#unreal-handoff) for those checks. Unreal import and gameplay verification are part of integration. Record completed integration against the exact source revision in the owning [technical plan or roadmap](../../Docs/Technical/DevelopmentRoadmap.md#blender-asset-integration).

| Asset | Blender sources | Status | Intended use and evidence |
| --- | --- | --- | --- |
| Expedition hero | [20k v2 for integration](Characters/MainHero/MainHero-Expedition-20k-v2.blend) · [Editable source](Characters/MainHero/MainHero-Expedition.blend) · [Previous 20k variant](Characters/MainHero/MainHero-Expedition-20k.blend) | **Готов к интеграции** | Rigged player character for expeditions. The selected v2 has 19,906 triangles. Blender views and deformations were checked. GS-009 records readiness on 2026-12-06. Import into Unreal and check silhouette and materials from the gameplay camera under the base Torch. [v2 comparison](Characters/MainHero/MainHero-Iteration2-Comparison.jpg) · [GS-009](../../Docs/OpenItems/GS-009-ArtDirection.md) |
| Liora | [v3 source](Characters/Liora/Liora-Chibi-v3.blend) · [20k variant](Characters/Liora/Liora-Chibi-v3-20k.blend) · [Rigged 20k for integration](Characters/Liora/Liora-Chibi-v3-20k-Rig.blend) | **Готов к интеграции** | Liora's character model in Camp. The selected rigged variant has 19,986 triangles and uses the expedition hero bone hierarchy. Pose checks and the skeletal FBX round trip passed in Blender. For the mesh export, use the project `unreal_skeletal` preset with `Armature` and its children, animation disabled, and textures embedded. Unreal import and gameplay review are part of integration. [Pose review](Characters/Liora/Liora-Rig-Poses.jpg) [Visual comparison](Characters/Liora/Liora-20k-Comparison.jpg) [Model review](../../Docs/OpenItems/GS-009-ArtDirection.md) |
