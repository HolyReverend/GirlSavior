# Technical development roadmap

Updated 2026-12-14. The player accepted steps 1–47, including [procedural chests](Roadmap/PlayableBaseline.md#step-46) and [puzzle visuals](Roadmap/PlayableBaseline.md#step-47). [Step 48, procedural small campfire](Roadmap/ExpeditionInteractiveAssets.md#step-48), is next. [Mechanics status](../GameDesign/MechanicsChecklist.md)

| Scope | Roadmap section |
| --- | --- |
| Steps 1–47, accepted scope and regressions | [Playable baseline](Roadmap/PlayableBaseline.md) · [Encounter rebalance](Roadmap/PlayableBaseline.md#step-37) · [Runtime rollout](Roadmap/PlayableBaseline.md#step-42) · [Abyss floors, walls and doors](Roadmap/PlayableBaseline.md#step-43) |
| Step 48, procedural small campfire | [Expedition interactive assets](Roadmap/ExpeditionInteractiveAssets.md) |
| Steps 49–59, six puzzles and five traps | [Further mechanics](Roadmap/FurtherMechanics.md) |
| Steps 60–64, procedural Camp objects and their integration | [Camp objects in Unreal Engine](Roadmap/CampObjects.md) |
| Steps 65–68, Shieldbearer, Summoner, Burrower and Rift Weaver | [Enemy mechanics](Roadmap/EnemyMechanics.md) |
| Steps 69–72, three heroine rescues and two new Expedition Table cards | [Heroine rescue mechanics](Roadmap/HeroineRescue.md) |
| Steps 73–84, the player character, three heroines and eight enemies | [Blender character production](Roadmap/BlenderCharacters.md) |
| Steps 85–88, lighting, fog, quality presets and performance | [Graphics](Roadmap/Graphics.md) |
| Steps 89–90, reusable UI elements and final interface | [Final interface production](Roadmap/FinalInterface.md) |
| Steps 91–93, camera movement, combat feedback and low health | [Gameplay camera effects](Roadmap/CameraEffects.md) |
| Steps 94–98, gameplay cues, acoustics, Camp, story, music and mix | [Audio](Roadmap/Audio.md) |

When expanding a step, carry its purpose, current design requirements and acceptance checks into the detailed plan. [Technical planning guide](../../Codex/TechnicalPlanning.md#carry-the-steps-intent-into-implementation)

## Blender asset integration

Review the [Blender asset register](../../Assets/Blender/AssetRegister.md) whenever creating or updating this roadmap. Add an asset-specific integration task only for a revision marked **Готов к интеграции** that still needs integration. Link its exact source revision and schedule it under the step that will use it. If that revision is already scheduled, update its existing task. If the planned revision returns to **В процессе**, remove it from scheduled integration until it is ready again. Completed integration remains in the historical record. Steps may still describe asset production and general pipeline work.
