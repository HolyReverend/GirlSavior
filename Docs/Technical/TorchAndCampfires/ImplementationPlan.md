# Step 8 · Expedition Torch and temporary safe rooms

**Status** — Step 8 is implemented and accepted. The 8D technical checks passed in UE 5.9 Editor and archived Win64 Development. The player confirmed manual acceptance on 2026-12-01. [Torch execution record](Torch.md#8a-execution-record--2026-12-01) · [Hearth execution record](CampfireLifecycle.md#8b-execution-record--2026-12-01) · [Saved route execution record](RouteAuthoring.md#8c-execution-record--2026-12-01) · [Integrated execution record](Acceptance.md#8d-execution-record--2026-12-01)

**Goal** — Give the expedition hero a reliable Torch, compare two light radii in the same room and play one optional timed refuge from the Expedition Table.

**Architecture** — The combat encounter applies a data-driven Torch to its bound hero. The expedition route admits ignition through its existing interaction flow. An authored hearth owns the one-use timer, a safe volume supplies the boundary, and the encounter enforces protection through its existing damage, movement and reinforcement paths.

**Engine** — Unreal Engine 5.9 Preview, the existing `GirlSavior` Runtime module, saved Blueprints and the existing Win64 Development target. [Implementation rules](../ImplementationRules.md) · [Current architecture](../Architecture.md)

**Design** — [Roadmap Step 8](../DevelopmentRoadmap.md#b-decisions-during-an-expedition) · [Torch](../../GameDesign/Mechanics/Expeditions/Torch.md) · [Safe rooms](../../GameDesign/Mechanics/Expeditions/SafeRooms.md) · [Wave rules](../../GameDesign/Mechanics/Encounters/EnemyWaves.md) · [GS-026](../../OpenItems/GS-026-TorchAndCampfires.md)

For future visual work, see the [design comparison of dynamic lighting options](../../GameDesign/Mechanics/Lighting/DynamicLightingOptions.md).

## Required skills

- Use `stage-orchestrator` when executing the complete stage. Follow the companion documents for the skills required by each pass.
- Use `ue-actor-component-architecture`, `ue-data-assets-tables` and `ue-lighting-and-lumen` for Torch and hearth ownership, authored parameters and lighting.
- Use `ue-gameplay-framework`, `ue-physics-collision` and `ue-ai-navigation` for route interaction, protection and enemy egress.
- Use `level-design`, `girlsavior-encounter-design` and `girlsavior-combat-feel` to check the refuge, pressure and warning readability.
- Use `girlsavior-expedition-content-validation`, `unreal-engine-skills-for-codex:unreal-mcp`, `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for saved assets, Automation, rendered PIE and the packaged run.

## Scope and dependencies

- The accepted Step 7 Liora route supplies live Pursuers and Shooters, the existing three-room progression and a permanently protected starting pocket. Its retreat lane, wave profiles, caches, rescue and exits remain the regression baseline. [Step 7 acceptance](../ExpeditionCombat/Acceptance.md#user-acceptance--2026-12-01)
- Start with the CP4 Torch settings. Compare `Base` and `Extended` as light settings for a controlled test. The playtest will establish the usable radii. Purchase costs, rank count and expansion of the Camp Campfire remain open in GS-026.
- Step 8 gives one free ignition per expedition and starts the protection and burn clock immediately. Step 10 will consume the one-time ignition signal for the guaranteed upgrade choice and hold gameplay and the burn clock while that choice is pending. Step 17 will capture the phase and remaining game time with the rest of the run and restore the pending reward separately. [Upgrade choice](../../GameDesign/Mechanics/Progression/ExpeditionUpgrades.md#как-проходит-выбор) · [Checkpoint contract](../SaveSystem/GameplayIntegration.md#expedition-checkpoint-capture-in-step-17)
- Step 9 uses the base Torch for mixed support checks. Place the first hearth on Liora's existing authored route so it can be reached through ordinary play. Confirm exact placement during the saved-map pass.

## Delivery order

| Pass | Deliverable | Gate before dependent work |
| --- | --- | --- |
| 8A | [Expedition Torch](Torch.md). Move the lamp out of the feedback presenter and author the two test settings. | One lamp on the combat pawn even without a presenter. Base is the default. Travel, pawn replacement, retry and defeat obey the lamp lifecycle. |
| 8B | [Hearth and interaction](CampfireLifecycle.md) and [temporary combat protection](CombatProtection.md). Add the state transition, activate the boundary, handle live threats and integrate waves. | Focused tests prove one ignition, timer and pause, protection in both directions, enemy egress, live projectile cleanup and fresh scheduling. The start pocket still works. |
| 8C | [Saved route and presentation](RouteAuthoring.md). Author one optional hearth in `RescueLiora` and wire its warning. | Fresh Editor readback resolves the saved catalog, bindings, geometry and navmesh. Scripted PIE reaches the hearth through ordinary interaction and reads all three states. |
| 8D | [Integrated acceptance](Acceptance.md). Exercise the normal Table route, both Torch settings, regressions and the cooked build. | Saved-world, Automation, rendered PIE and Win64 Development evidence recorded. The user completes the manual visibility and refuge checklist. |

## Integrated acceptance

- From the same camera and encounter setup, the base Torch leaves enough information to walk and react. The extended Torch gives earlier information about a route, cover or a threat. Both allow normal enemy pursuit. Attack warnings are readable at the edge of and beyond the base light.
- From the Table, the hero can bypass the hearth or ignite it during pursuit. A live enemy already inside breaks off and walks out. A live projectile already inside is neutralized. The boundary blocks attacks in both directions while the hero can walk out and return.
- The flame counts down while the hero is outside and freezes during pause. It warns before going out, the protection expires, combat resumes on the regular schedule, and the same hearth cannot be lit again in that run. A new expedition restores an available hearth.
- The accepted rescue, retreat, exits and settlement still work, and the old protected start remains usable. Record exact timestamps, wave occupancy, visible cues and the manual playtest result in [Acceptance](Acceptance.md).
