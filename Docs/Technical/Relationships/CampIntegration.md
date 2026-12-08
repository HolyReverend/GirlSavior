# Camp meeting points and Stories

[Step 22 plan](ImplementationPlan.md) · [Relationship interface](../../GameDesign/Mechanics/Camp/RelationshipInterface.md) · [Camp roles](../../GameDesign/Mechanics/Camp/CampHub.md#роли-героинь) · [Camp layout](../CampPrototype/CampScene.md) · [Step 21 reader contract](../VisualNovel/CampPlayback.md)

## Meeting points and shared view

Use the saved `/Game/Maps/TestMaps/CampPrototype` map and its existing Campfire upgrade station, Liora `BP_CampHeroine` bound to `DA_Heroine_Liora`, and Expedition Table. Liora's existing rescue-gated availability in `Camp/GirlSaviorCampHeroine.cpp` stays independent of support selection. Verify the NPC and Table are separately targetable on foot with Table I and without a shelter. Use the existing Liora actor as the meeting point for all `ExpeditionTable` scenes, with the Table interaction continuing to serve mission preparation.

| Surface | Owning files and proposed change |
| --- | --- |
| Campfire | Extend `Camp/GirlSaviorCampPlayerControllerProgression.cpp` and `Camp/GirlSaviorCampUpgradeWidget.h/.cpp`. Preserve the existing progression action and show the introduction or its resume action. Add an «Истории» tab beside progression on the Campfire page. |
| Stories | Add proposed `UGirlSaviorCampStoriesWidget` in `Camp/GirlSaviorCampStoriesWidget.h/.cpp` under the existing Campfire modal. Use Camp portraits and a read-only projection of committed history and next step. Include the current stage, most recent personal episode, an expandable completed-episode list and either the next condition or the meeting location. After progress is exhausted, show the selected stage and history. Before rescue, show an empty journal state. Stories directs the player to the physical meeting point. |
| Liora's topic list | Extend `AGirlSaviorCampPlayerController::OpenHeroineInfo` in `Camp/GirlSaviorCampPlayerController.cpp` and `UGirlSaviorCampHeroineInfoWidget` in `Camp/GirlSaviorCampWidgets.h/.cpp`. Keep portrait, description and skills. Show resume or new named personal scenes before the available ordinary topic. Start only after a deliberate selection and a fresh eligibility check. |
| World prompt | In `AGirlSaviorCampPlayerController::SetDisplayedTarget` and its refresh path, project the story label for the selected meeting. Show «Продолжить сцену» for its saved point, «Личное событие» for a new personal scene, or «Поговорить» for ordinary talk. Refresh prompt text even when the target actor stays the same and the projected label changes. Preserve existing distance, occlusion and competing-target rules. |

Build journal, topics and prompt from the [same committed story rules](ProgressionAndPersistence.md#proposed-campaign-state). Combine that result with saved-point priority at the correct meeting, current bindings and Camp readiness. For an unavailable binding or saved row, use the existing recovery convention and a consistent journal status. Treat resume, fresh start and recovery as separate explicit actions. Recompute on modal entry, verified write, report acknowledgement and return to walking. Keep view state local to the controller and widgets. NPC actor and Blueprint presentation consume the result without storing relationship state.

## Reader and saved assets

- Replace the single-scene entry in `Camp/GirlSaviorCampPlayerControllerStory.cpp` with a proposed `OpenCampStory(FName SceneId, EGirlSaviorCampStoryMeeting Meeting, bool bResume, bool bRestartFromRecovery)`. Use a small native meeting enum for Campfire and Liora by the Table. Resolve the real source modal and expected saved point at activation. Use the same `UGirlSaviorVisualNovelSession` with current visit, page and campaign identity. Recovery should direct the player back to the same meeting's panel.
- Keep the panel until the reader is ready or the recovered point's clear succeeds. On entry/restart failure, restore that same panel and its last eligible focus. On completion, defer or saved exit, return to Camp walking with the same pawn and camera after input release. Keep modal priority for results and the existing uncertain-write barrier. Confirm before replacing a different scene's saved point and show its title.
- Preserve `DA_CampPrototype`, `WBP_CampHeroineInfo`, the Campfire controls and `WBP_VisualNovel`. Bind the new journal page in the existing Campfire panel. Reuse Hero and Liora portraits and Campfire art for the introduction. For Table scenes, bind a proposed `/Game/Art/Textures/Story/T_VN_ExpeditionTable_Background` as a reusable backdrop for `ExpeditionTable` in `UGirlSaviorVisualNovelCatalog`. Use a still framed from the existing Camp map as the Step 22 backdrop. Import it without a new Blender asset or Camp layout dependency. Confirm the background and portrait references survive saved asset reload and cook.
- At 1280×720 and 1920×1080 with mouse and keyboard, verify visible focus and wrapping text, back navigation, interruption and recovery from both meetings. Check that the same E, Esc or confirm press cannot immediately reopen or advance another surface. Show location and reason in text so the two meeting states remain understandable with sound muted and without color cues.

## Required skills

- `game-quest-narrative-architect` and `visual-novel` for one progression projection and source-aware entry, resume and exit.
- `gamedev-ux-designer`, `gamedev-ui-designer` and `gamedev-accessibility-specialist` for Stories, topic order, focus and readability. Assign implementation to the project `unreal-ui-ux` role.
- `ue-ui-umg-slate`, `ue-input-system`, `ue-importing-content` and `unreal-engine-skills-for-codex:unreal-mcp` for modal routing and assets.
- `ue-pie-python`, `girlsavior-visual-review` and `ue-run-tests` for rendered and saved-map checks.
