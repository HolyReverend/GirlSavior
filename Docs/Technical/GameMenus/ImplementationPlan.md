# Step 24 — Main menu, pause and Continue

This plan records the current menu implementation. The [seamless transition plan](../SeamlessExpeditions/ImplementationPlan.md) owns the planned Continue destination contract.

> Execute in dependency order and record results in [Verification](Verification.md).

**Goal** — Start a clean or existing playthrough from the packaged Main Menu and return to it safely from Camp, an expedition, or the visual novel.

**Architecture** — The menu reads the verified campaign and dispatches to the existing Camp, expedition, and story owners. Camp and combat retain control of gameplay pause. User settings persist through `UGirlSaviorGameUserSettings` independently of campaign storage.

**Tech stack** — Unreal 5.9 Preview, native UMG, Enhanced Input, Win64 Development.

[Roadmap step 24](../Roadmap/PlayableBaseline.md#step-24) · [Menu design](../../GameDesign/Mechanics/Interface/GameMenus.md) · [Player checks](../../OpenItems/GS-023-GameMenusPlaytest.md)

## Scope and dependencies

- Use the accepted step 23 runtime in the current checkout, including its uncommitted changes. Preserve existing Camp results, story request state, support ranks, expedition launch and recovery.
- Start New Game in the saved Camp level. The presentation of events before Camp remains with [GS-044](../../OpenItems/GS-044-OpeningSequence.md).
- Provide working settings and four initial Unreal quality levels. Steps 99–100 own preset tuning and performance verification. Steps 113–114 own music integration and full mix verification. Steps 105–106 own the reusable UI kit and final interface pass.
- Use a dedicated cooked Main Menu world and keep Demo as the editor startup map. Use the existing saved Camp definition for its maps and catalogs.
- Use isolated user directories and save namespaces for tests. Manual acceptance and test build cleanup follow the project implementation rules.

## Execution order

| Pass | Work | Gate |
| --- | --- | --- |
| 24A | [Read verified progress and replace a campaign](CampaignAndContinue.md#campaign-storage) | Fresh and interrupted reset tests establish when the menu may enter Camp. |
| 24B | [Main Menu and destination admission](CampaignAndContinue.md#destination-admission) | New Game and Camp Continue reach the authored map. Expedition Continue reaches the existing held checkpoint. Pending results retain credited rewards. |
| 24C | [Pause and direct story exit](PauseAndStory.md) | Camp, results, combat and story route Esc and leave through their current state owners. A direct story exit requires a verified line. A saved deferred story survives expedition travel. |
| 24D | [Shared settings](Settings.md) | User preferences apply from Main Menu and pause. Video preview rolls back while the world is paused. Keyboard edits reject conflicts. |
| 24E | [Integrated checks](Verification.md) | Editor build, focused and full Automation, rendered Unreal cases and Win64 Development evidence are recorded. Player verdict remains an explicit gate. |

24C presentation and 24D settings can start once their interfaces are fixed here. Integrate and verify them in pass order. Keep report and recovery widgets compatible with existing Blueprint subclasses.

## Review focus

- A cold start between the two reset writes must never offer the old campaign once the replacement is verified.
- A missing profile must never become eligible for Continue by opening the menu.
- Menu-origin resume must keep the authored Camp map for extraction and recovery.
- A pending result must resume with the original credit and await one acknowledgement. Deferred story state must survive checkpoint restoration.
- Escape must cancel a confirmation or preview from its focused control, including in paused worlds and narrow windows.

## Required skills

- `writing-plans` and `stage-orchestrator` for execution order, handoffs and recorded evidence.
- `ue-gameplay-framework`, `ue-serialization-savegames` and `ue-ui-umg-slate` for travel, campaign transactions and native menus.
- `ue-run-tests`, `ue-pie-python`, `ue5-performance-packaging` and `verification-before-completion` for technical acceptance.
