# Technical development roadmap

Updated 2026-12-17. Steps 1–53 and [Magic Shooting Gallery, now 63](Roadmap/PlayableBaseline.md#step-63) are accepted. [Step 54](Roadmap/PlayableBaseline.md#step-54) is accepted. [Steps 55 and 56](SeamlessExpeditions/Execution56.md#joint-player-review) were accepted together. [Step 57](SeamlessExpeditions/Execution57.md) was accepted. [Step 58 was accepted](SeamlessExpeditions/Execution58.md#player-acceptance). [Step 59 was accepted](SeamlessExpeditions/Execution59.md#player-acceptance). [Step 60 was accepted](SeamlessExpeditions/Execution60.md#player-acceptance). [Step 61 was accepted](SeamlessExpeditions/Execution61.md#player-acceptance). [Step 62 was accepted](SeamlessExpeditions/Execution62.md#player-acceptance). The next feature is [Betraying Floor](Roadmap/FurtherMechanics.md#step-64). [Mechanics status](../GameDesign/MechanicsChecklist.md)

| Scope | Roadmap section |
| --- | --- |
| Steps 1–63, accepted scope and regressions | [Playable baseline](Roadmap/PlayableBaseline.md) · [Encounter rebalance](Roadmap/PlayableBaseline.md#step-37) · [Runtime rollout](Roadmap/PlayableBaseline.md#step-42) · [Abyss floors, walls and doors](Roadmap/PlayableBaseline.md#step-43) |
| Accepted steps 54–62, same-world expeditions | [Seamless expeditions](Roadmap/SeamlessExpeditions.md) · [Implementation plan](SeamlessExpeditions/ImplementationPlan.md) |
| Steps 64–68, five traps | [Further mechanics](Roadmap/FurtherMechanics.md) |
| Steps 69–73, procedural Camp objects and their integration | [Camp objects in Unreal Engine](Roadmap/CampObjects.md) |
| Steps 74–77, Shieldbearer, Summoner, Burrower and Rift Weaver | [Enemy mechanics](Roadmap/EnemyMechanics.md) |
| Steps 78–81, three heroine rescues and two new physical rescue entrances | [Heroine rescue mechanics](Roadmap/HeroineRescue.md) |
| Steps 82–93, the player character, three heroines and eight enemies | [Blender character production](Roadmap/BlenderCharacters.md) |
| Steps 94–99, lighting on integrated assets (94–96), reactive floor fog, quality presets and performance | [Graphics](Roadmap/Graphics.md) |
| Steps 100–101, reusable UI elements and final interface | [Final interface production](Roadmap/FinalInterface.md) |
| Steps 102–104, camera movement, combat feedback and low health | [Gameplay camera effects](Roadmap/CameraEffects.md) |
| Steps 105–109, gameplay cues, acoustics, Camp, story, music and mix | [Audio](Roadmap/Audio.md) |
| Steps 110–120, columns, decor, eight room styles and breakable props | [Expedition room interiors](Roadmap/RoomInteriors.md) |

When expanding a step, carry its purpose, current design requirements and acceptance checks into the detailed plan. [Technical planning guide](../../Codex/TechnicalPlanning.md#carry-the-steps-intent-into-implementation)

## Blender asset integration

Review the [Blender asset register](../../Assets/Blender/AssetRegister.md) whenever creating or updating this roadmap. Add an asset-specific integration task only for a revision marked **Готов к интеграции** that still needs integration. Link its exact source revision and schedule it under the step that will use it. If that revision is already scheduled, update its existing task. If the planned revision returns to **В процессе**, remove it from scheduled integration until it is ready again. Completed integration remains in the historical record. Steps may still describe asset production and general pipeline work.
