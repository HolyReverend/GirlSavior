# Step 14 · Semi-random expedition assembly implementation plan

**Goal** — Resolve one playable expedition layout and its room settings at departure from the Expedition Table. Give QA the exact resolved layout so it can reproduce a run and Step 17 can restore it later.

**Architecture** — Camp supplies confirmed mission identity and a snapshot of permanent progress. A bounded C++ planner fits room modules into authored mission shapes and returns a value record. The destination builds that record into a resident world, then the existing encounter, rescue and settlement systems start the run.

**Baseline** — GirlSavior at `7ca1ba0`, Unreal Engine 5.9 Preview, Windows. Use the accepted Steps 12 and 13 as the physical and gameplay controls. [Current architecture](../Architecture.md) · [Room connection acceptance](../ExpeditionRoomConnections/Acceptance.md#12d-execution-record--2026-12-02) · [Fixed rescue acceptance](../FixedTwoBranchRescue/Acceptance.md#13d-execution-record--2026-12-02)

**Technology** — Unreal C++, Data Assets and room Blueprints, resident same-level actors, existing Recast navigation, Unreal Automation and Win64 Development.

**Design** — [Roadmap Step 14](../Roadmap/PlayableBaseline.md#step-14-semi-random-assembly) · [Selection formula](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md) · [Route assembly](../../GameDesign/Mechanics/Expeditions/ExpeditionRouteVision.md#как-собирается-одна-вылазка) · [Room connections](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomConnections.md) · [Project implementation rules](../ImplementationRules.md)

## Scope and proposed implementation

- Exercise all five design profiles in deterministic native fixtures. For the first playable implementation, expose generated `Rescue.Liora` through an Editor/Win64 Development opt-in on the normal Table start. Use the accepted authored rescue as the normal control and the only first-pass fallback for that mission. Existing authored cards and their replay and access rules continue to use their current paths. [Launch integration](LaunchAndReplay.md)
- Use two authored rescue shapes with one full branch path of 11 or 12 rooms. The rescue profile's required sequence sets its lower bound to 11. Both shapes have two rooms per branch for the two practice encounters and retain both extraction points. Generate geometry and content within the permissions of each slot. Use the wider 9–12 formula range where the fixture profile allows it. [Layout and validation](LayoutAndValidation.md)
- Select resident actor modules for the first catalog. The connection validator and accepted grayboxes already work with actors on a shared level. A map package per room would add a separate visibility, collision and navigation readiness cycle. A free-form graph would require solving route semantics and geometry together. Authored shapes let the first implementation vary modules and route length while checking both against the accepted mission rules. [World assembly skill](../../../.agents/skills/girlsavior-expedition-world-assembly/SKILL.md)
- Steps 15 and later author playable puzzle, trap and additional encounter variants. Step 16 and the later heroine progression work supply live rank data. Step 17 owns durable checkpoint writes, Continue and state restoration. Steps 18 and 20 supply the playable Resource Gathering and Reconnaissance objectives. Steps 26–31 carry the generator into standard launch for all expedition types, then step 32 consumes the chosen room and variant for interiors. [Progress between expeditions](../Roadmap/PlayableBaseline.md#c-progress-between-expeditions) · [Generation rollout](../Roadmap/ExpeditionGeneration.md) · [Interior checks](../Roadmap/FirstSession.md#lighting-and-interior-checks) · [Checkpoint contract](../SaveSystem/GameplayIntegration.md#expedition-checkpoint-capture-in-step-17)

## Delivery order

| Pass | Deliverable | Gate for dependent work |
| --- | --- | --- |
| **14A · Launch budget and selection · verified** | Implement progress projection for the five design profiles, seeded length and selection math, typed content compatibility and resolved settings. [Budget and selection](BudgetAndSelection.md) | Five worked examples match design. Isolated tests cover boundaries, filtered weights, caps, repeats, tiers and unavailable content. [14A execution record](BudgetAndSelection.md#14a-execution-record) |
| **14B · Layout fitting and admission · verified** | Fit both rescue shapes from prepared slots and modules. Validate the resolved record, saved catalog and destination shell. [Layout and validation](LayoutAndValidation.md) | Pinned inputs reproduce the same layout. Native tests reject invalid joins, blocked retreat and objective bypass. Both saved witnesses passed physical and navigation checks. [14B execution record](LayoutAndValidation.md#14b-execution-record) |
| **14C · Table, destination and record · verified in scripted PIE** | Bind the preflight result to the trusted launch. Materialize it before encounter admission. Carry and export the resolved record. Implement same-mission fallback and two recovery paths. [Launch and replay](LaunchAndReplay.md) | The Table starts both lengths. Rejected preflight preserves the draft. Setup failure and timeout return to Camp with input held. The generated and fallback records reproduce with a fresh RunId. [14C execution record](LaunchAndReplay.md#14c-execution-record) |
| **14D · Playable and packaged acceptance · accepted** | Compared the five fixture profiles across seeds and exercised both lengths through the real Table, with verified fallback and fixed-route controls. [Acceptance](Acceptance.md) | Focused and full Automation, rendered PIE and fresh Win64 Development passed the technical checks. The player accepted 14D and deferred the return-arrow design to a separate gameplay navigation document. [14D execution record](Acceptance.md#14d-execution-record) |

## Cross-pass contracts

- Count rooms along one full path including the start and final room. Distinguish that count from total placements and rooms a player actually visits. Resolve progression, length draw, selected layout and settings for one launch. Pawn replacement, room re-entry and content inspection read the resolved values.
- Reserve mission objectives and exits before drawing free slots. The active openings, placed geometry, total cap consumption and usable enemy approaches all belong to admission. The objective must control the only forward route to final extraction. Each reachable room before objective completion must have a walkable retreat to the early exit.
- Stable IDs identify the mission, shape, room instance, template, variant, connection and gameplay source. An opening is scoped to its room instance. Save-facing values contain those IDs and numeric decisions. Live references stay with the destination world.
- Record which seed, shapes and variants ran, including distinct reasons for rejection and fallback. Prove real travel, input, interactions and outcomes on the selected content. Track balance as a playtest in [GS-036](../../OpenItems/GS-036-ExpeditionRoomSelection.md) and pacing in [GS-006](../../OpenItems/GS-006-ExpeditionPacing.md).

## Required skills

- `stage-orchestrator` for executing the whole step and tracking pass evidence. Use the project `unreal-qa` agent for the stable gameplay and Win64 Development matrix.
- `girlsavior-expedition-world-assembly` for join fitting, materialization and retreat. `girlsavior-expedition-content-validation` for the saved Table-to-world path and packaged content. `level-design` and `girlsavior-encounter-design` for the short and long branch and pressure checks.
- `ue-cpp-foundations` and `ue-data-assets-tables` for the typed records and saved catalogs. `ue-run-tests` and `ue-pie-python` for Automation and rendered play checks. Each companion lists its more specific skills.
