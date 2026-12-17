# Step 17 · Expedition checkpoints implementation plan

This plan records the Table-era active checkpoint design. The [seamless transition plan](../SeamlessExpeditions/ImplementationPlan.md) owns the planned active checkpoint, multiple suspended runs and resume through their matching doors.

**Goal** — Resume the same active expedition after closing the game. Restore the last verified marker and the run state recorded there, then let the player continue from a paused world.

**Baseline** — Unreal Engine 5.9 Preview, native C++ rules, authored room and mission assets, and UMG. Step 16 is accepted, and the pre-step campaign codec wrote v9 and accepted Camp as its only durable destination. Route replay, loot restore and rescue receipts supply parts of the solution. [Current architecture](../Architecture.md) · [Implementation rules](../ImplementationRules.md) · [Step 16 evidence](../HeroWeaponProgression/Acceptance.md)

**Design** — [Roadmap Step 17](../Roadmap/PlayableBaseline.md#c-progress-between-expeditions) · [Save and resume](../../GameDesign/Mechanics/Progression/SaveProgress.md#что-сохраняется-в-вылазке) · [Puzzle resume](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md#возврат-и-продолжение) · [Menus](../../GameDesign/Mechanics/Interface/GameMenus.md#меню-паузы) · [GS-022](../../OpenItems/GS-022-SaveProgressPlaytest.md)

## Scope and dependencies

- Cover campaigns launched through the Expedition Table. The current content includes both Weapon Searches and their resource replays, fixed and generated Liora rescue, and Stonebreaker Hunt. Exercise Combat Clear where an existing trusted fixture admits it. Isolated direct combat maps retain their own lifecycle. [Mission admission and saved bindings](RouteAndObjectives.md)
- Write at initial launch, first accepted room entry, before rescue activation, and on the transition to main objective completion. The captured layout, doors, objectives, loot, XP and combat share one bank generation. The schedule and arbitration have one owner. [Checkpoint transactions](CampaignTransactions.md#capture-boundaries)
- Use a Continue action at the existing Camp Expedition Table and a small expedition pause/exit surface. Step 21 adds the saved scene resume path. Step 24 connects it and expedition Continue to the full title menu, settings and New Game. [Travel and presentation](ResumeAndAcceptance.md#player-entry-and-pause)
- Use the rescue phase and prerequisites already present in fixed and generated Liora routes. Step 41 and [steps 79–82](../Roadmap/HeroineRescue.md) add trap state and altar liberation to typed owner records under the same checkpoint boundary. The [interior pilot](../ExpeditionInteriors/RuntimeIntegration.md) covers restoring selected decor. Resource Gathering gets its objective in Step 18. [Roadmap](../DevelopmentRoadmap.md)

## Ownership

The campaign save subsystem verifies and publishes the committed snapshot. The expedition session validates the original run and carries an explicit resume intent across the existing trusted travel handoff. The encounter coordinates capture and reconstruction. The route and each gameplay owner supply typed values and apply them before simulation resumes. UMG reads the committed marker and presents pause, retry and recovery.

## Delivery order

| Pass | Deliverable | Check before the next dependent pass |
| --- | --- | --- |
| 17A · Campaign contract | Add the optional typed active-run record, schema validation and verified transactions. Start the genuine v9 fixture and collect storage baseline measurements. [Campaign transactions](CampaignTransactions.md) | Round-trip one snapshot, migrate a genuine v9 campaign copy, inject write/read-back errors, and prove that a stale operation cannot replace an active snapshot or revive a settled run. [Verified 2026-12-04](Acceptance.md#17a-campaign-storage) |
| 17B · Route and objectives | Capture and reconstruct authored and generated routes, entry markers, shared gates, puzzle/cache/loot state and mission objective transitions. Stage pre-activation and post-evacuation state. [Route and objectives](RouteAndObjectives.md) | Read back saved maps and generated assignments, reconstruct each gate side and prove all three puzzle states. Before rescue activation verify zero charge and absence of an objective receipt, unlock and objective XP. After evacuation verify the exact receipt, award and XP. [17B evidence](Acceptance.md#17b-route-and-objectives) |
| 17C · Combat and progression | Capture and restore the hero, weapons, wave sources, live threats, run XP, support slots and effects, and upgrade choices. [Combat and run state](CombatAndRunState.md) | Compare a paused restore to the source state, then let both advance under the same actions. Check an exhausted barrier, an unfinished turret, one queued wave, one active attack or projectile, and an exact pending reward choice. [17C evidence](Acceptance.md#17c-combat-and-run-state) |
| 17D · Travel and Continue | Wire capture to the normal Table launch, bind resume through trusted travel, and expose pause, checkpoint label, Retry and exit. [Travel and presentation](ResumeAndAcceptance.md) | In rendered PIE, exit mid-run and reopen via the Table. Confirm a frozen world at the saved marker, a single release, and intact banks after invalid content or failed travel. [17D evidence](Acceptance.md#17d-live-checkpoint-and-continue) |
| 17E · Integrated acceptance | Run focused and full Automation, saved-content readback, rendered PIE, fresh-process Win64 Development and player acceptance. Measure checkpoint size and runtime cost. [Acceptance](ResumeAndAcceptance.md#verification-matrix) | Record each result, evidence, remaining playtest gaps and the cleanup disposition. |

## Integrated acceptance

- Restore the actual ordered route, variant and connection data, the entering opening and the shared gate from both sides. A closed gate still blocks movement. Navigation cues reflect the restored room history and gate state.
- Reopen all three puzzle and chest states with the same resolved rewards. Roll back post-checkpoint changes together. An already claimed chest and applied rescue award give no second credit.
- Restore the same hero stats and resources, XP by source, fixed support slot order, ability state, enemies, pending waves and threats. Paused wall time leaves gameplay durations unchanged.
- Restart from the inactive rescue portal at zero charge and from verified evacuation with the correct bag, XP and forward-pressure state. Extraction or defeat clears the active checkpoint only with the verified terminal result.
- Preserve older Campaign data, exact-retry behavior, the latest verified record on failure, and the existing full-menu dependency. Track actual execution in a Step 17 acceptance record and update [GS-022](../../OpenItems/GS-022-SaveProgressPlaytest.md) when evidence exists.

## Required skills

- `stage-orchestrator` for whole-step delivery, with the project profiles `unreal-ui-ux` for live Unreal UI work and `unreal-qa` for end-to-end verification.
- `save-systems` and `ue-serialization-savegames` for compatibility, typed snapshots and transaction verification.
- `ue-gameplay-framework`, `girlsavior-expedition-world-assembly` and `girlsavior-expedition-content-validation` for trusted travel, exact reconstruction and saved content.
- `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for Automation, live gameplay and Win64 evidence.
