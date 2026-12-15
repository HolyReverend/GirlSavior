# Technical development roadmap

Updated 2026-12-15. The player accepted steps 1–53, most recently [Magic Mirrors](Roadmap/PlayableBaseline.md#step-53). [Step 54, Magic Shooting Gallery](Roadmap/FurtherMechanics.md#step-54) is next. [Mechanics status](../GameDesign/MechanicsChecklist.md)

| Scope | Roadmap section |
| --- | --- |
| Steps 1–53, accepted scope and regressions | [Playable baseline](Roadmap/PlayableBaseline.md) · [Encounter rebalance](Roadmap/PlayableBaseline.md#step-37) · [Runtime rollout](Roadmap/PlayableBaseline.md#step-42) · [Abyss floors, walls and doors](Roadmap/PlayableBaseline.md#step-43) |
| Steps 54–59, one puzzle and five traps | [Further mechanics](Roadmap/FurtherMechanics.md) |
| Steps 60–64, procedural Camp objects and their integration | [Camp objects in Unreal Engine](Roadmap/CampObjects.md) |
| Steps 65–68, Shieldbearer, Summoner, Burrower and Rift Weaver | [Enemy mechanics](Roadmap/EnemyMechanics.md) |
| Steps 69–72, three heroine rescues and two new Expedition Table cards | [Heroine rescue mechanics](Roadmap/HeroineRescue.md) |
| Steps 73–84, the player character, three heroines and eight enemies | [Blender character production](Roadmap/BlenderCharacters.md) |
| Steps 85–90, lighting on integrated assets (85–87), reactive floor fog, quality presets and performance | [Graphics](Roadmap/Graphics.md) |
| Steps 91–92, reusable UI elements and final interface | [Final interface production](Roadmap/FinalInterface.md) |
| Steps 93–95, camera movement, combat feedback and low health | [Gameplay camera effects](Roadmap/CameraEffects.md) |
| Steps 96–100, gameplay cues, acoustics, Camp, story, music and mix | [Audio](Roadmap/Audio.md) |
| Steps 101–111, columns, decor, eight room styles and breakable props | [Expedition room interiors](Roadmap/RoomInteriors.md) |

When expanding a step, carry its purpose, current design requirements and acceptance checks into the detailed plan. [Technical planning guide](../../Codex/TechnicalPlanning.md#carry-the-steps-intent-into-implementation)

## Blender asset integration

Review the [Blender asset register](../../Assets/Blender/AssetRegister.md) whenever creating or updating this roadmap. Add an asset-specific integration task only for a revision marked **Готов к интеграции** that still needs integration. Link its exact source revision and schedule it under the step that will use it. If that revision is already scheduled, update its existing task. If the planned revision returns to **В процессе**, remove it from scheduled integration until it is ready again. Completed integration remains in the historical record. Steps may still describe asset production and general pipeline work.
