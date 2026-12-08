# Dialogue content and runner

[Step 21 plan](ImplementationPlan.md) · [CSV format](../../Narrative/Dialogues/README.md) · [Dialogue design](../../GameDesign/Mechanics/VisualNovel/VisualNovelDialogue.md) · [Liora](../../Narrative/Characters/Liora.md)

## Authoring and runtime

1. Finish [the introduction CSV](../../Narrative/Dialogues/Camp/Camp_PostRescue_Liora_Introduction.csv) using the existing columns. Keep `C01_M01` and `C01_M01_Liora_D01`. Use the [authoring example](../../Narrative/Dialogues/README.md#пример-ветвления) for the wiring. Give Hero and Liora speaking lines and two local replies with distinct reactions. The story references and the design's route and storm topics provide the writing brief. Both branches reach a final line with `Exit=Complete`. The author supplies the finished copy and direction, and records the reviewed status in [Scenes.csv](../../Narrative/Dialogues/Scenes.csv). Keep the two `Gameplay` scenes in the source registry for later integration.
2. Reuse [GirlSaviorDialogueTableRows.h](../../../GirlSavior/Source/GirlSavior/Story/GirlSaviorDialogueTableRows.h). Reimport through the native Unreal DataTable CSV path. `Name` is the permanent row key. Order replies by `DialogueNumber`. Keep `Direction` and the registry's `SourceFile` as authoring metadata. Runtime uses assets from the package and reads `FText` by row key. Keep player text and any future translation keys independent from saved row keys.
3. Use `UGirlSaviorVisualNovelCatalog` in `Source/GirlSavior/Story/GirlSaviorVisualNovelCatalog.h/.cpp` to bind the tables, scene definitions and presentation assets. The saved `DA_CampPrototype` holds its `VisualNovelCatalog` reference. Resolve a bound scene with `FindBoundVisualNovelScene`, then use runner validation and current visit facts when deciding whether to show the offer in 21C.

| Proposed asset under `/Game` | Row type or responsibility |
| --- | --- |
| `Data/DataTables/Story/DT_DialogueScenes` | `FGirlSaviorDialogueSceneRow` from `Scenes.csv` |
| `Data/DataTables/Story/DT_DialogueSpeakers` | `FGirlSaviorDialogueSpeakerRow` from `Speakers.csv` |
| `Data/DataTables/Story/DT_DialogueEmotions` | `FGirlSaviorDialogueEmotionRow` from `Emotions.csv`. Add Hero and Liora's `Default` entries after portrait import. |
| `Data/DataTables/Story/DT_Dialogue_C01_M01` | `FGirlSaviorDialogueRow` from the introduction CSV |
| `Data/DataAssets/Story/DA_VisualNovelCatalog` | Actual table bindings by stable scene ID, background, portrait placement and native/UMG presentation class |

The native `FGirlSaviorDialogueRunner` in `Story/GirlSaviorDialogueRunner.h/.cpp` validates and copies the scene rows. Pass `FGirlSaviorDialogueVisitFacts` by value from the live campaign on start and from the saved checkpoint on restore. The runner exposes the current line, eligible choices and available exit.

| Operation | Contract |
| --- | --- |
| `StartScene` / `RestoreScene` | Resolve the explicit entry by key, or the saved line and ordered draft with the saved visit facts. Validate the path from entry through its recorded choices. Restore the same logical position without firing earlier effects. Return a typed unavailable-position result if resolution fails. |
| `AdvanceLine` | Follow the current line's local `NextRowName` only when the graph expects a continuation. A choice and a terminal line require their own intents. |
| `SelectChoice` | Require an eligible choice ID for this line. Append it to the draft and follow its target or return its authored exit. The introduction applies local reactions. A later scene can map a known `DraftOutcomeId` to a typed draft result. |
| `RequestCompletion` | Return the terminal outcome and draft only at the explicit ending. The Camp scene owner forwards that request to the save subsystem. [Transactions](CampaignPersistence.md#transactions) |

Both reply rows use `FromRowName` to point to one question. Every playable line has exactly one route forward, a choice group or an explicit exit. Every reply has a target line or an explicit exit. Conditions and draft outcomes are typed in C++ when an authored scene uses them. The introduction uses no conditional predicates or campaign choices. Its entry fact is the committed Liora rescue. The runner resolves any future registered conditions from frozen visit facts and the current draft. Unknown authored IDs fail validation.

## Verification

- Extend `GirlSavior.Story.DialogueDataTableImport` in [DialogueDataTableImportTests.cpp](../../../GirlSavior/Source/GirlSavior/Tests/DialogueDataTableImportTests.cpp). Check actual CSV columns and Cyrillic, stable keys including case-insensitive duplicates before conversion, speaker and emotion references, local line targets and matching row context. For runtime-admitted graphs, check reachable lines, exclusive exit shape, a reachable explicit ending for each admitted branch, and rejection of a choice group with zero eligible replies in a reachable state. The source registry can still contain drafts.
- Add `GirlSavior.Story.DialogueRunner.Branching` and `GirlSavior.Story.DialogueRunner.Restore` in `Tests/DialogueRunnerTests.cpp`. Walk the introduction through each reply and compare its reaction key and common terminal. Reject stale or foreign choice IDs. Restore at the choice and after a selected reply, then repeat after changing text and row order. Exercise broken targets and an unavailable saved row as separate controls.
- Add a saved-content test for the actual Camp catalog reference, all needed imported assets and their row types, and the published graph. Compare the imported introduction against its source CSV so a stale reimport fails. [Cooked check](Verification.md#execution-and-evidence)
- When editing a playable scene, keep existing decision, reaction and terminal keys reachable with their original choice history. Start the tests from the CSV and the saved table, advance to those keys, then verify both routes finish and earlier save positions restore. Use the actual visited lines to check history and skip so that inserting a line does not tie the test to an obsolete number of advances.

## Required skills

- `dialogue-systems` for graph validation, deterministic transitions and stable IDs.
- `game-quest-narrative-architect` for the introduction and its later progression link.
- `ue-data-assets-tables`, `unreal-engine-skills-for-codex:unreal-mcp` and `ue-testing-debugging` for DataTable import, saved bindings and validation.
