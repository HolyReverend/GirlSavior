# Technical development roadmap

> The accepted Camp build groups its expedition paths in two adjoining rooms and uses a single Abyss. The planned three-path update is tracked separately below. The [Camp build](Roadmap/CampPlatform70.md) was accepted on 2026-12-18. Numbered milestones keep their existing acceptance records. [Current design](../GameDesign/Mechanics/Expeditions/SeamlessTravel.md).

Updated 2026-12-19. Steps 1–78 are accepted. [Shieldbearer accepted](Shieldbearer/Execution.md). [Summoner accepted](Summoner/Execution.md). [Burrower accepted](Burrower/Execution.md). [Rift Weaver accepted](RiftWeaver/Execution.md). Next is [Step 79, Liora — Storm Shackles](Roadmap/HeroineRescue.md#step-79). [Camp acceptance](Roadmap/PlayableBaseline.md#camp) · [Mechanics status](../GameDesign/MechanicsChecklist.md)

| Scope | Roadmap section |
| --- | --- |
| Steps 1–78, accepted scope and regressions | [Playable baseline](Roadmap/PlayableBaseline.md) · [Seamless expeditions, steps 54–62](Roadmap/PlayableBaseline.md#seamless-expeditions) · [Camp, steps 70–74](Roadmap/PlayableBaseline.md#camp) |
| Steps 75–78, accepted enemy mechanics | [Enemy mechanics](Roadmap/EnemyMechanics.md) |
| Steps 79–82, three heroine rescue objectives for the story campaign | [Heroine rescue mechanics](Roadmap/HeroineRescue.md) |
| Steps 83–94, the player character, three heroines and eight enemies | [Blender character production](Roadmap/BlenderCharacters.md) |
| Steps 95–100, lighting on integrated assets (95–97), reactive floor fog, quality presets and performance | [Graphics](Roadmap/Graphics.md) |
| Steps 101–104, three expedition paths, [playable Campfire and Table screens](Roadmap/CampExpeditionFlow.md#playable-camp-screens) and the story campaign | [Camp and expedition flow](Roadmap/CampExpeditionFlow.md) |
| Steps 105–106, reusable UI elements, [Camp screen production](Roadmap/FinalInterface.md#camp-screen-production) and final interface | [Final interface production](Roadmap/FinalInterface.md) |
| Steps 107–109, camera movement, combat feedback and low health | [Gameplay camera effects](Roadmap/CameraEffects.md) |
| Steps 110–114, gameplay cues, acoustics, Camp, story, music and mix | [Audio](Roadmap/Audio.md) |
| Steps 115–125, columns, decor, eight room styles and breakable props | [Expedition room interiors](Roadmap/RoomInteriors.md) |

When expanding a step, carry its purpose, current design requirements and acceptance checks into the detailed plan. [Technical planning guide](../../Codex/TechnicalPlanning.md#carry-the-steps-intent-into-implementation)

## Blender asset integration

Review the [Blender asset register](../../Assets/Blender/AssetRegister.md) whenever creating or updating this roadmap. Add an asset-specific integration task only for a revision marked **Готов к интеграции** that still needs integration. Link its exact source revision and schedule it under the step that will use it. If that revision is already scheduled, update its existing task. If the planned revision returns to **В процессе**, remove it from scheduled integration until it is ready again. Completed integration remains in the historical record. Steps may still describe asset production and general pipeline work.
