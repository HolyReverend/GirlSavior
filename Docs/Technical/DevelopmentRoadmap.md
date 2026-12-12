# Technical development roadmap

Updated 2026-12-12. The playable baseline covers steps 1–33. The player accepted shared expedition route variety. Step 34 pilots small transition and rest rooms on the accepted Liora layouts. The asset production pilots can start from the current baseline. [Step 33 acceptance](ExpeditionRouteVariety/Execution.md#player-acceptance) · [Step 34](Roadmap/ExpeditionGeneration.md#step-34) · [Mechanics status](../GameDesign/MechanicsChecklist.md)

| Scope | Roadmap section |
| --- | --- |
| Steps 1–32, accepted scope and regressions | [Playable baseline](Roadmap/PlayableBaseline.md) |
| Steps 33–35, route variety, small rooms and medium interactive halls | [Shared route variety](Roadmap/PlayableBaseline.md#step-33) · [Small transition and rest rooms](Roadmap/ExpeditionGeneration.md#step-34) · [Medium interactive halls](Roadmap/ExpeditionGeneration.md#step-35) |
| Step 36, room formation across generated expeditions | [Room formation rollout](Roadmap/ExpeditionGeneration.md#step-36) |
| Step 37, encounter density and workload across generated expeditions | [Encounter and workload rebalance](Roadmap/ExpeditionGeneration.md#step-37) |
| Steps 38–42, runtime expedition planning, exact Continue, launch pilots, long routes and rollout | [Runtime expedition generation](Roadmap/RuntimeExpeditionGeneration.md) |
| Steps 43–44, procedural interiors and representative environments | [First-session environments](Roadmap/FirstSession.md#steps-43-and-44) |
| Steps 45–48, traps, altars, audio, graphics and later heroines | [Further mechanics and production](Roadmap/FurtherProduction.md) |
| Steps 49–50, reusable UI elements and final interface | [Final interface production](Roadmap/FinalInterface.md) |
| Steps 51–54, one playable asset per pipeline pilot | [Asset production pilots](Roadmap/AssetProduction.md) |
| Step 55, lighting on integrated assets | [Post-integration lighting](Roadmap/AssetProduction.md#post-integration-lighting) |

When expanding a step, carry its purpose, current design requirements and acceptance checks into the detailed plan. [Technical planning guide](../../Codex/TechnicalPlanning.md#carry-the-steps-intent-into-implementation)

## Blender asset integration

Review the [Blender asset register](../../Assets/Blender/AssetRegister.md) whenever creating or updating this roadmap. Add an asset-specific integration task only for a revision marked **Готов к интеграции** that still needs integration. Link its exact source revision and schedule it under the step that will use it. If that revision is already scheduled, update its existing task. If the planned revision returns to **В процессе**, remove it from scheduled integration until it is ready again. Completed integration remains in the historical record. Steps may still describe asset production and general pipeline work.
