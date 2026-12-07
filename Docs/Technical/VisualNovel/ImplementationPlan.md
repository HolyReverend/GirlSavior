# Visual novel mode implementation plan

**Status** · Roadmap Step 21 in progress. [Execution record](Acceptance.md)

**Goal** · After Liora's rescue is saved, the player can start her introduction at the Campfire, make a choice, save partway through and resume at the same line after restarting the game. Explicit completion records the introduction once and returns control to Camp.

**Architecture** · Unreal Engine 5.9 Preview imports the existing narrative CSVs as DataTables. A native dialogue runner interprets the graph. The Camp controller owns the active scene and input handoff. UMG shows the scene, and the campaign save subsystem verifies and publishes lasting changes.

[Roadmap](../Roadmap/FirstSession.md#heroine-stories-and-an-integrated-first-session) · [Visual novel design](../../GameDesign/Mechanics/VisualNovel/VisualNovel.md) · [First rescue story](../../Narrative/Story/FirstRescue.md) · [GS-021 playtest](../../OpenItems/GS-021-VisualNovelPlaytest.md)

## Starting point and scope

- The normal route is the saved Expedition Table → Liora rescue → Camp results → Campfire in `/Game/Maps/TestMaps/CampPrototype`. The current Campfire opens hero progression. Step 21 adds the introduction and its resume action to that interaction, using Liora's committed roster entry in a ready campaign. [Camp and expedition entry points](../Architecture/EntryPoints.md#camp-and-expedition-table)
- The introduction `C01_M01` started as a one-line fragment. Step 21 uses the existing CSV format and reflected row types to deliver a conversation with two portraits, a local response choice and a shared final line. [Dialogue content](DialogueContent.md)
- Step 21 includes manual reading, auto, read skip, history, panel hide, reading settings, save and return to Camp, confirmed discard, and explicit completion. The journal and personal episodes belong to Step 22, the request and its rewards to Step 23, and direct story Continue plus the full settings shell to Step 24. [Reading and exit](CampPlayback.md) · [Campaign state](CampaignPersistence.md)
- Proposed choices for this plan are the Campfire's existing panel as the entry point, the illustrated Camp background, a small reading page backed by the future shared user-settings class, and an additive v14 save record. The final player-facing lines and the portrait composition are deliverables of Step 21.

## Delivery order

| Pass | Deliverable | Gate |
| --- | --- | --- |
| 21A | [Finish the introduction and build the dialogue runner](DialogueContent.md#authoring-and-runtime) | The actual CSVs import. Both replies reach the explicit ending through the expected reactions. Broken graphs fail validation, and an old row ID still resolves after a text edit. |
| 21B | [Add campaign transactions and versioned recovery](CampaignPersistence.md#transactions) | Genuine v13 fixtures are captured before changing the codec. Focused tests cover exact replay, read marks, unchanged and uncertain writes, and preservation of expedition and result data. |
| 21C | [Wire the Campfire, reader, portraits and settings](CampPlayback.md#camp-entry-and-exit) | From the saved Camp map, mouse and keyboard can enter, save, resume and finish. Opening or closing input never activates the next action. Esc, modal focus and movement recover through the actual controller. |
| 21D | [Verify the integrated route and collect player acceptance](Verification.md#execution-and-evidence) | Focused and full Automation pass, the saved-map PIE and fresh Win64 Development checks have evidence, and the player records a separate verdict. |

21A and v13 fixture capture can proceed together. 21B uses the stable dialogue identities from 21A. 21C consumes the runner and verified transactions. Use `stage-orchestrator` when implementing the whole step.

## Integrated acceptance

- In a fresh campaign played through the normal route, the introduction appears after rescue is committed and Camp reports are handled. A migrated campaign with Liora already rescued can also start the introduction. After successful completion and restart, the Campfire offers its hero progression panel.
- A cold restart from a saved choice restores the same line, ordered replies and settled frame. A separate save made after choosing retains that draft and follows its branch. The current line is fully visible and reading starts in manual mode.
- At 1280 × 720 and 1920 × 1080 the speaker, long replies and keyboard focus are legible with audio muted and reduced motion. Opening history or the scene menu during motion suspends playback. Returning restores a valid focus target.
- Save, discard and completion restore Camp controls after their required writes succeed. A failed write leaves a usable scene and retry. A restart after a verified completion write yields one introduction outcome. A removed row has a player-visible recovery path.
- Record implementation and player results separately in the future `Acceptance.md`. [Verification matrix](Verification.md) · [GS-022 save checks](../../OpenItems/GS-022-SaveProgressPlaytest.md)

## Required skills

- `stage-orchestrator` for executing and accepting the complete roadmap step.
- `dialogue-systems`, `game-quest-narrative-architect` and `visual-novel` for authored branches, campaign prerequisites and the reading flow.
- `ue-serialization-savegames` and `save-systems` for the campaign checkpoint and compatible writes.
- `ue-ui-umg-slate`, `ue-input-system` and `gamedev-accessibility-specialist` for the reader, input handoff and accessible focus.
- `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python`, `ue5-performance-packaging` and `verification-before-completion` for Automation, PIE, cooked gameplay and evidence.
