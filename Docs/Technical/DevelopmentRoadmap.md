# Technical development roadmap

Updated 2026-12-08. The playable baseline covers steps 1–24, including Main Menu, pause and Continue. The next step is 25, Torch and campfire lighting. Expedition generation follows in steps 26–31, before procedural room interiors. The asset production pilots can start from the current baseline. [Step 24 acceptance](GameMenus/Verification.md#player-verdict) · [Mechanics status](../GameDesign/MechanicsChecklist.md)

| Scope | Roadmap section |
| --- | --- |
| Steps 1–24, accepted scope and regressions | [Playable baseline](Roadmap/PlayableBaseline.md) |
| Step 25, Torch and campfire lighting | [Lighting comparison](Roadmap/FirstSession.md#step-25) |
| Steps 26–31, expedition balance, teaching routes and generation rollout | [Generation for all expeditions](Roadmap/ExpeditionGeneration.md) |
| Steps 32–33, procedural interiors and representative environments | [First-session environments](Roadmap/FirstSession.md#steps-32-and-33) |
| Steps 34–37, traps, altars, audio, graphics and later heroines | [Further mechanics and production](Roadmap/FurtherProduction.md) |
| Steps 38–39, reusable UI elements and final interface | [Final interface production](Roadmap/FinalInterface.md) |
| Steps 40–43, one playable asset per pipeline pilot | [Asset production pilots](Roadmap/AssetProduction.md) |

## Blender asset integration

Review the [Blender asset register](../../Assets/Blender/AssetRegister.md) whenever creating or updating this roadmap. Add an asset-specific integration task only for a revision marked **Готов к интеграции** that still needs integration. Link its exact source revision and schedule it under the step that will use it. If that revision is already scheduled, update its existing task. If the planned revision returns to **В процессе**, remove it from scheduled integration until it is ready again. Completed integration remains in the historical record. Steps may still describe asset production and general pipeline work.
