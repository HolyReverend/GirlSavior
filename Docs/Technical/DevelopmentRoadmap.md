# Technical development roadmap

> The current Camp design groups four expedition paths in two adjoining rooms and uses a single Abyss. The [Camp build](Roadmap/CampPlatform70.md) was accepted on 2026-12-18. Numbered milestones keep their existing acceptance records. [Current design](../GameDesign/Mechanics/Expeditions/SeamlessTravel.md).

Updated 2026-12-18. Steps 1–74 are accepted. Next is [Step 75, Shieldbearer](Roadmap/EnemyMechanics.md#step-75). [Camp acceptance](Roadmap/PlayableBaseline.md#camp) · [Mechanics status](../GameDesign/MechanicsChecklist.md)

| Scope | Roadmap section |
| --- | --- |
| Steps 1–74, accepted scope and regressions | [Playable baseline](Roadmap/PlayableBaseline.md) · [Seamless expeditions, steps 54–62](Roadmap/PlayableBaseline.md#seamless-expeditions) · [Camp, steps 70–74](Roadmap/PlayableBaseline.md#camp) |
| Steps 75–78, Shieldbearer, Summoner, Burrower and Rift Weaver | [Enemy mechanics](Roadmap/EnemyMechanics.md) |
| Steps 79–82, three heroine rescues through one shared entrance | [Heroine rescue mechanics](Roadmap/HeroineRescue.md) |
| Steps 83–94, the player character, three heroines and eight enemies | [Blender character production](Roadmap/BlenderCharacters.md) |
| Steps 95–100, lighting on integrated assets (95–97), reactive floor fog, quality presets and performance | [Graphics](Roadmap/Graphics.md) |
| Steps 101–102, reusable UI elements and final interface | [Final interface production](Roadmap/FinalInterface.md) |
| Steps 103–105, camera movement, combat feedback and low health | [Gameplay camera effects](Roadmap/CameraEffects.md) |
| Steps 106–110, gameplay cues, acoustics, Camp, story, music and mix | [Audio](Roadmap/Audio.md) |
| Steps 111–121, columns, decor, eight room styles and breakable props | [Expedition room interiors](Roadmap/RoomInteriors.md) |

When expanding a step, carry its purpose, current design requirements and acceptance checks into the detailed plan. [Technical planning guide](../../Codex/TechnicalPlanning.md#carry-the-steps-intent-into-implementation)

## Blender asset integration

Review the [Blender asset register](../../Assets/Blender/AssetRegister.md) whenever creating or updating this roadmap. Add an asset-specific integration task only for a revision marked **Готов к интеграции** that still needs integration. Link its exact source revision and schedule it under the step that will use it. If that revision is already scheduled, update its existing task. If the planned revision returns to **В процессе**, remove it from scheduled integration until it is ready again. Completed integration remains in the historical record. Steps may still describe asset production and general pipeline work.
