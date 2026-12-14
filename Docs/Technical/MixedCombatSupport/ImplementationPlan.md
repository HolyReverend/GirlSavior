# Step 9 · Heroine support in mixed combat

**Status** — 9A through 9D are technically verified. The player accepted the 9D mechanics overall. The current turret schedule was used throughout the comparison, and the alternative timing remains a candidate. Step 5 delivered the six rank-0 abilities. Steps 7 and 8 supplied the rescue waves and the 950 cm base Torch. [9A evidence](OffensiveAbilities.md#9a-execution-record--2026-12-01) · [9B evidence](SairaAndHUD.md#9b-execution-record--2026-12-01) · [9C evidence](CombatCues.md#9c-execution-record--2026-12-01) · [9D evidence](Acceptance.md#9d-execution-record--2026-12-01) · [Player acceptance](Acceptance.md#player-acceptance--2026-12-01) · [Support baseline](../HeroineSupport/ImplementationPlan.md#execution-record--2026-11-29) · [Wave acceptance](../ExpeditionCombat/Acceptance.md) · [Torch acceptance](../TorchAndCampfires/Acceptance.md)

**Goal** — Establish what each heroine and pair contributes with each weapon, and whether the player can still identify the next attack and choose where to aim or retreat. Deliver the missing barrier recovery readout and prove Ida's two mechanical cues with simple props. [Roadmap Step 9](../Roadmap/PlayableBaseline.md#step-9-heroine-support-in-mixed-combat) · [Support rules](../../GameDesign/Mechanics/Heroines/HeroineSupport.md) · [GS-018](../../OpenItems/GS-018-HeroineSupportPlaytest.md)

## Architecture and boundaries

The Expedition Table resolves up to two owned heroines. The session carries their ordered slots into the encounter. On a claimed launch, `AGirlSaviorCombatEncounter` configures `UGirlSaviorSupportRun` from those slots and attaches it to the bound hero. The encounter supplies physical room, camera, protection and eligible targets. The fire component owns the next legal shot. The damage receiver commits barrier and health losses. The HUD reads state and the feedback presenter draws confirmed events. Keep those responsibilities and the existing saved rank-0 assets. [Current architecture](../Architecture.md) · [Selection and travel](../HeroineSupport/SelectionAndTravel.md) · [Implementation rules](../ImplementationRules.md)

Use the current UE 5.9 Preview project and Win64 Development target. Keep the saved weapon tuning, wave profiles, rescue eligibility and campaign schema. Capture the turret hitch comparison before a decision on its default. Step 10 owns temporary cards and step 23 owns purchased support ranks. [Final props and comparative frame cost](../../OpenItems/GS-009-ArtDirection.md) remain open. [Turret experiment](../ExpeditionCombat/CombatExperiments.md#ida-turret-timing) · [Roadmap](../DevelopmentRoadmap.md)

## Required skills

- Use `stage-orchestrator` for full-stage execution, `girlsavior-combat-design` for timing and loadout comparisons, and `girlsavior-combat-feel` for identifying threats during simultaneous effects.
- Use `ue-actor-component-architecture` for run and pawn lifetime, `ue-ui-umg-slate` for the barrier readout and `ue-niagara-effects` for confirmed cues.
- Use `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for focused assertions, rendered Play In Editor (PIE) and the cooked game. Each pass lists its authoring and review skills.

## Delivery order

| Pass | Deliverable | Gate for the next pass |
| --- | --- | --- |
| 9A · Offensive abilities | Reproduce the current behavior on the combat fixture. Pin Liora's hit and jump rules and Ida's slot-switch deadline. Compare the turret schedules. [Offensive checks](OffensiveAbilities.md) | Confirmed damage, shot indices and deadlines match the stated cases. Record the turret decision or carry the current default into the mixed run with the candidate explicitly pending. |
| 9B · Saira and vitals | Pin damage and refill order. Expose one read-only recovery deadline to the HUD and show it beside the combined barrier. [Defensive checks and HUD](SairaAndHUD.md) | Timed tests and the visible widget agree after a hit, pause, refill and pawn rebind. |
| 9C · Presentation | Connect the two test props and correct cue discrepancies exposed by the six ability briefs. [Authoring and readback](CombatCues.md) | Fresh Editor readback and rendered clips show each cue from a real trigger and clear it on teardown. Record overlap observations for the mixed pass. |
| 9D · Mixed combat | Run the three-weapon comparison, isolated rescue trial, ordinary Table route, packaged regression and player checklist. [Matrix and acceptance](Acceptance.md) | Archive comparable measurements and individual player observations. Record failed, deferred and accepted checks separately. |

9A and 9B can be exercised independently. Integrate both before 9C. Start 9D with one confirmed build and the recorded turret policy. If a cue or rule changes after a comparison, rerun the affected weapon and its matching control.

## Completion

- [x] Six rank-0 abilities agree with their linked briefs at the boundaries tested in 9A and 9B. Both Ida props and Saira's readout work through the normal encounter, HUD and presenter.
- [x] Results cover **seven support compositions × three weapons**. Each has a comparable clear, damage and rescue hold record, including failed attempts. The ordinary Table round trip verifies eligibility, cleanup and the next launch.
- [x] Record the overall manual result. The player confirmed skill effects, turret animation and dash. Detailed observations on threat recognition and the choice of escape path remain in the playtest cards.
- [x] Record builds, Automation, PIE, packaged results and the player's verdict in the acceptance document. Update the roadmap, current architecture and affected playtest cards only from observed changes. GS-018 also tracks later purchases and requests.
