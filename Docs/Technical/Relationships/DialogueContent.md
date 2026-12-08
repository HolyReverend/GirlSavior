# Liora's published dialogue

[Step 22 plan](ImplementationPlan.md) · [Liora's narrative brief](../../Narrative/Characters/Liora.md) · [CSV format](../../Narrative/Dialogues/README.md) · [Dialogue and choices](../../GameDesign/Mechanics/VisualNovel/VisualNovelDialogue.md) · [Stage 21 content wiring](../VisualNovel/DialogueContent.md)

## Scene contract

Proposed IDs use the existing location and type convention. The entries after the introduction are new. All play through the visual novel reader.

| Scene ID | Place and replay | Authoring and exits |
| --- | --- | --- |
| `C01_M01` | `Campfire`, `Meet`, `OncePerCampaign` | Existing introduction, with published row keys and both reply paths preserved. Completion unlocks trust and ordinary conversation. |
| `C02_T01` | `ExpeditionTable`, `Talk`, `Repeatable` | Liora compares the hero's route notes with landmarks she remembers. Ordinary replies can change the immediate reaction. The ending carries no story milestone. |
| `C02_S01` | `ExpeditionTable`, `Story`, `OncePerCampaign` | Trust episode. Liora shares the old crossing sketch and explains why she stopped guiding ships through storms. Reach an explicit `Complete` after the hero hears her out or helps with her Camp work. |
| `C02_S02` | `ExpeditionTable`, `Story`, `OncePerCampaign` on committed outcome | Liora expresses her own interest before the choice. Offer close friendship, mutual romance, and postponement. Friendship and romance each lead to a distinct reaction and final `Complete` line. The romance path includes Liora's clear agreement before completion. Postponement is a choice with `Exit=Defer` and no draft outcome. |
| `C02_S03` and `C02_S04` | `ExpeditionTable`, `Story`, `OncePerCampaign` each | Separate friendship and romance follow-ups respectively. Each reflects the chosen relationship through time spent together in Camp. Completion adds a journal entry. |

## Implementation and authoring

- At execution assign Russian scene text, final titles and choice wording to the project `narrative-writter` role. Supply this scene contract, the existing introduction, Liora's biography and the [first rescue story](../../Narrative/Story/FirstRescue.md). Put route discussion and character reactions in the dialogue, with no promise of purchases, extra combat power or new region access from relationship choices.
- Add one CSV per new scene under `Docs/Narrative/Dialogues/Camp/`. Proposed names are `Camp_PostRescue_Liora_RouteNotes.csv`, `Camp_PostRescue_Liora_Trust.csv`, `Camp_PostRescue_Liora_Closeness.csv`, `Camp_PostRescue_Liora_Friendship.csv` and `Camp_PostRescue_Liora_Romance.csv`. Register them in `Docs/Narrative/Dialogues/Scenes.csv` with permanent scene and entry keys and their replay policy. Use the existing speakers and portrait rows. Authoring owns the new line IDs and preserves them once published.
- In `Story/GirlSaviorDialogueRunner.h/.cpp`, recognize only the two new `DraftOutcomeId` keys `LioraFriendship` and `LioraRomance` on the corresponding choices in `C02_S02`. Expose the resulting typed draft from the runner after replaying ordered selections. Reject outcome IDs outside the registered scene and row type, zero or multiple relationship drafts on a reachable Complete path, and any draft on a Defer path. Leave `ConditionId` empty for these graphs. Mutual interest is established in the scene before the choice. Campaign eligibility remains in the [story rules](ProgressionAndPersistence.md#proposed-campaign-state).
- Keep `AdvanceLine`, explicit `Complete` and draft replay behavior. In `Story/GirlSaviorVisualNovelSession.h/.cpp` and `Camp/GirlSaviorCampPlayerControllerStory.cpp`, make a valid `SelectChoice` with a resulting `Defer` exit submit the verified defer operation using the question line and ordered choice IDs. The runner must restore that exact exit with those IDs. If the operation fails, the same reader exposes retry with the captured intent. Rebuilding a frame never submits an exit on its own.
- In Unreal, reimport `DT_DialogueScenes` and import `DT_Dialogue_C02_T01` and `DT_Dialogue_C02_S01` through `DT_Dialogue_C02_S04` under `/Game/Data/DataTables/Story/` using the existing native dialogue row structs. Save the table bindings by ID in `/Game/Data/DataAssets/Story/DA_VisualNovelCatalog` and keep its existing reference from `DA_CampPrototype`. Put next-action labels and meeting names in the Camp view layer. Store approved per-scene titles with existing catalog entries or the corresponding scene rows as localized text. [Presentation wiring](CampIntegration.md#reader-and-saved-assets)

## Content checks

- Extend `GirlSavior.Story.DialogueDataTableImport` and `GirlSavior.Story.SavedDialogueContent` in `Tests/DialogueDataTableImportTests.cpp`. Compare each source and imported row by stable key and value. Verify Cyrillic text, speakers, portrait references, entry and scene metadata, each saved catalog binding and the existing introduction's two paths.
- Add `GirlSavior.Story.LioraRelationships` in `Tests/DialogueRunnerTests.cpp` and extend `GirlSavior.Story.VisualNovelReader`. Walk both outcomes to their distinct endings, postpone at the choice, restore all three paths from saved identifiers, and check that a restored story frame does not modify campaign state. Exercise malformed outcomes, missing targets, invalid choice IDs and unexpected exits. Check that Skip and Auto stop at the choice and at explicit completion.

## Required skills

- `game-quest-narrative-architect`, `dialogue-systems` and `visual-novel` for scene authoring, draft rules and reading controls.
- `ue-data-assets-tables` and `unreal-engine-skills-for-codex:unreal-mcp` for import, saved bindings and asset readback.
- `test-driven-development`, `ue-testing-debugging` and `ue-run-tests` for graph, saved asset and reader checks.
