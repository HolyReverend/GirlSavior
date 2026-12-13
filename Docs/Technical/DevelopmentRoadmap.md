# Technical development roadmap

Updated 2026-12-13. The player accepted steps 1–44. Step 45, Abyss doors and gates, is next. [Steps 38–42 acceptance](RuntimeExpeditionGeneration/Execution.md#player-acceptance-and-cleanup) · [Mechanics status](../GameDesign/MechanicsChecklist.md)

| Scope | Roadmap section |
| --- | --- |
| Steps 1–44, accepted scope and regressions | [Playable baseline](Roadmap/PlayableBaseline.md) · [Encounter rebalance](Roadmap/PlayableBaseline.md#step-37) · [Runtime rollout](Roadmap/PlayableBaseline.md#step-42) |
| Step 43, accepted on 2026-12-13 | [Procedural floors](Roadmap/PlayableBaseline.md#step-43) · [Material instance and player acceptance](AbyssFloor/Execution.md#player-acceptance-and-variants) |
| Step 44, accepted on 2026-12-13 | [Deep Masonry and opening visibility](Roadmap/PlayableBaseline.md#step-44) · [Player acceptance](AbyssWalls/Execution.md#acceptance) |
| Step 45, next | [Abyss doors and gates](Roadmap/AbyssRoomArt.md#step-45) |
| Steps 46–47, procedural interiors and representative environments | [First-session environments](Roadmap/FirstSession.md#steps-46-and-47) |
| Steps 48–51, traps, altars, audio, graphics and later heroines | [Further mechanics and production](Roadmap/FurtherProduction.md) |
| Steps 52–53, reusable UI elements and final interface | [Final interface production](Roadmap/FinalInterface.md) |
| Steps 54–57, Liora via Blender and three procedural Unreal Engine assets | [Asset production pilots](Roadmap/AssetProduction.md) |
| Step 58, lighting on integrated assets | [Post-integration lighting](Roadmap/AssetProduction.md#post-integration-lighting) |
| Steps 59–61, camera movement, combat feedback and low health | [Gameplay camera effects](Roadmap/CameraEffects.md) |

When expanding a step, carry its purpose, current design requirements and acceptance checks into the detailed plan. [Technical planning guide](../../Codex/TechnicalPlanning.md#carry-the-steps-intent-into-implementation)

## Blender asset integration

Review the [Blender asset register](../../Assets/Blender/AssetRegister.md) whenever creating or updating this roadmap. Add an asset-specific integration task only for a revision marked **Готов к интеграции** that still needs integration. Link its exact source revision and schedule it under the step that will use it. If that revision is already scheduled, update its existing task. If the planned revision returns to **В процессе**, remove it from scheduled integration until it is ready again. Completed integration remains in the historical record. Steps may still describe asset production and general pipeline work.
