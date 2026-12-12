# Technical development roadmap

Updated 2026-12-12. The playable baseline covers steps 1–37. The player accepted mixed room formation and the revised encounters. Step 38 begins runtime expedition generation. [Step 36 acceptance](ExpeditionRoomFormation/Execution.md#player-acceptance) · [Step 37 acceptance](ExpeditionEncounterRebalance/Execution.md#player-acceptance-and-cleanup) · [Mechanics status](../GameDesign/MechanicsChecklist.md)

| Scope | Roadmap section |
| --- | --- |
| Steps 1–36, accepted scope and regressions | [Playable baseline](Roadmap/PlayableBaseline.md) · [Shared route variety](Roadmap/PlayableBaseline.md#step-33) · [Room formation rollout](Roadmap/PlayableBaseline.md#step-36) |
| Step 37, accepted encounter density and workload across generated expeditions | [Encounter and workload rebalance](Roadmap/ExpeditionGeneration.md#step-37) |
| Steps 38–42, runtime expedition planning, exact Continue, launch pilots, long routes and rollout | [Runtime expedition generation](Roadmap/RuntimeExpeditionGeneration.md) |
| Steps 43–45, create and integrate Abyss floors, walls and doors | [Abyss room art](Roadmap/AbyssRoomArt.md) |
| Steps 46–47, procedural interiors and representative environments | [First-session environments](Roadmap/FirstSession.md#steps-46-and-47) |
| Steps 48–51, traps, altars, audio, graphics and later heroines | [Further mechanics and production](Roadmap/FurtherProduction.md) |
| Steps 52–53, reusable UI elements and final interface | [Final interface production](Roadmap/FinalInterface.md) |
| Steps 54–57, Liora via Blender and three procedural Unreal Engine assets | [Asset production pilots](Roadmap/AssetProduction.md) |
| Step 58, lighting on integrated assets | [Post-integration lighting](Roadmap/AssetProduction.md#post-integration-lighting) |
| Steps 59–61, camera movement, combat feedback and low health | [Gameplay camera effects](Roadmap/CameraEffects.md) |

When expanding a step, carry its purpose, current design requirements and acceptance checks into the detailed plan. [Technical planning guide](../../Codex/TechnicalPlanning.md#carry-the-steps-intent-into-implementation)

## Blender asset integration

Review the [Blender asset register](../../Assets/Blender/AssetRegister.md) whenever creating or updating this roadmap. Add an asset-specific integration task only for a revision marked **Готов к интеграции** that still needs integration. Link its exact source revision and schedule it under the step that will use it. If that revision is already scheduled, update its existing task. If the planned revision returns to **В процессе**, remove it from scheduled integration until it is ready again. Completed integration remains in the historical record. Steps may still describe asset production and general pipeline work.
