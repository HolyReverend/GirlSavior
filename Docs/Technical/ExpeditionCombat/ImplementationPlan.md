# Step 7 · Wave pressure and combat feedback

**Status** — Complete. 7A native admission, 7B saved wave wiring and 7C damage cues passed technical checks. 7D passed the automated, scripted PIE and Win64 Development regressions. The user accepted the manual 7D checklist on December 1, 2026. [7A record](WaveRouteAndLifecycle.md#7a-execution-record--2026-12-01) · [7B record](RescueRouteAuthoring.md#7b-execution-record--2026-12-01) · [7C record](DamageFeedback.md#7c-execution-record--2026-12-01) · [7D record](Acceptance.md#7d-execution-record--2026-12-01) · [User acceptance](Acceptance.md#user-acceptance--2026-12-01)

**Goal** — From the Expedition Table, play Liora’s saved rescue with rare reinforcements on approach and exit and stronger pressure during the active rescue. The player can leave the portal zone, retreat through the open back route, and return to resume charging. Barrier absorption, barrier break and nonlethal injury have distinct feedback.

**Architecture** — The trusted Camp launch and native route own mission admission, objective phase and gates. The encounter resolves the effective wave profile and reuses the existing scheduler, live registry, attack budget and loot path. The combat presenter consumes resolved damage and owns the cosmetic reactions.

**Engine** — Unreal Engine 5.9 Preview, the existing `GirlSavior` Runtime module, saved maps and Data Assets. Follow the [implementation rules](../ImplementationRules.md) and [code and asset map](../Architecture.md).

**Design** — [Roadmap step 7](../Roadmap/PlayableBaseline.md#b-decisions-during-an-expedition) · [Combat audit](../../GameDesign/CombatDesignUEDelta.md) · [Wave rules](../../GameDesign/Mechanics/Encounters/EnemyWaves.md) · [Pressure profiles](../../GameDesign/Mechanics/Expeditions/ExpeditionDifficulty.md#стартовые-профили-давления) · [Heroine rescue](../../GameDesign/Mechanics/Expeditions/HeroineRescue.md) · [Enemy attack feedback](../../GameDesign/Mechanics/Encounters/EnemyAttackFeedback.md)

## Required skills

Use `stage-orchestrator` to execute and record the full step, `girlsavior-encounter-design` to assess wave approach and pace, `girlsavior-combat-feel` to assess cue priority, and `girlsavior-expedition-content-validation` to trace the saved and cooked Table launch. Use `unreal-engine-skills-for-codex:unreal-mcp` for live Editor work, `ue-run-tests` for Automation and `ue-pie-python` for scripted rendered PIE. Each companion lists its implementation skills. [Unreal skill routing](../../../Codex/UnrealSkills.md)

## Starting point and constraints

- The saved map `/Game/Maps/TestMaps/RescueLiora` uses the CP3 scheduler for reinforcement arrival, validation and retirement. Placed-only expeditions and the standalone `CombatPrototypeRoute` retain their existing entry points. [CP3 scheduler](../CombatPrototype/EnemyWaves.md#4-schedule-revalidate-and-commit)
- Preserve the accepted Step 6 contract. The portal needs 30 cumulative in-zone game seconds. A verified evacuation unlocks the gate and applies the reward once. The existing receipt and settlement arbitration handles early exit, lethal damage and uncertain writes. The wave state lives only in the active run. [Route state](../HeroineRescue/RouteAndState.md) · [Persistence and loot](../HeroineRescue/PersistenceAndLoot.md)
- Keep the planned shared limits at 8 occupied places, at most 4 per group, at most 2 Shooters and 1 Charger and at least 3 game seconds between committed groups. Supported authored gameplay names follow the [project layout](../../../Codex/ProjectLayout.md#gameplay-class-and-blueprint-names). Designer-editable Data Asset parameters have Russian descriptions.
- The [turret and shotgun comparisons](CombatExperiments.md) have independent playtest decisions. Attack timing, weapon tuning, the production Torch and temporary campfires, new enemy roles, modular routes and checkpoint persistence have their own design or roadmap work.

## Delivery order

| Pass | Increment | Check before moving on |
| --- | --- | --- |
| 7A · Native wave admission | Bind a trusted rescue, select its effective profile and keep one authoritative reservation and live roster. [Wave route and lifecycle](WaveRouteAndLifecycle.md) | Native fixtures admit a rescue with zero placed gate enemies, reject invalid content, and exercise a reservation through phase, room and terminal changes. |
| 7B · Saved route | Author Liora’s actual map, profile, entrance slots and Table roster. [Saved route authoring](RescueRouteAuthoring.md) | Read back the saved packages, verify the catalog and play the closed-gate retreat and return from the Table. |
| 7C · Damage cues | Separate barrier break from absorption and add a local hero reaction. [Damage feedback](DamageFeedback.md) | The same volley can show absorption, break, health loss and defeat. A bound hero recovers from hurt with gameplay input and death handling intact. |
| 7D · Integrated acceptance | Exercise pressure, readability and settlement across rendered PIE and cooked Win64 Development. [Acceptance](Acceptance.md) | Evidence covers the real Table flow and regressions, and the user records the manual PIE result. |

7A precedes 7B. 7C can proceed against the existing combat fixtures while 7B is in progress. 7D uses the integrated 7B and 7C result.

## Integrated acceptance

- In a clean campaign, start Liora’s mission from the Table with the default pistol. Launch the portal, leave its zone and retreat while the forward gate is closed. Return and accumulate 30 seconds in the zone. After verified evacuation, cross the gate and return to Camp with the named result and Liora unlocked.
- Record the effective profile, live and reserved counts, how long the player waits for a visible threat, and the escape lane when dash is cooling down. Enemies already alive carry across profiles when eligible. A reservation from the previous profile cannot spawn or reset the minimum group gap.
- Compare isolated hits and a mixed fight under the existing Torch fixture with sound muted and without relying on cue colors. The player can identify whether the barrier held or broke, whether health was lost, and where to move to avoid the next attack.
- Verify abort, lethal completion boundary, verified rescue followed by defeat, and a fresh retry of an incomplete rescue. Preserve the existing Camp result, loadout and loot behavior. Record playtest observations for the later branched route in [GS-013](../../OpenItems/GS-013-EnemyWavePressure.md) and [GS-014](../../OpenItems/GS-014-RescueTrialPlaytest.md).
