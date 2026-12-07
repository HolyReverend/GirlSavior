# Camp integration and reading

[Step 21 plan](ImplementationPlan.md) · [Reading](../../GameDesign/Mechanics/VisualNovel/VisualNovelReading.md) · [Sprite staging](../../GameDesign/Mechanics/VisualNovel/VisualNovelSprites.md) · [Campfire scene mockup](../../../Arts/Visions/VisualNovel/CampVisualNovel-GroupDialogue-v5.png)

## Camp entry and exit

1. Keep the placed `BP_CampfireUpgradeStation` and its normal interaction. Extend the Campfire branch of `AGirlSaviorCampPlayerController::OpenProgressionStation` and `UGirlSaviorCampUpgradeWidget` to show the named introduction action, or **Продолжить сцену** for its saved point. Keep the existing purchase action reachable in the same panel. The Workshop and heroine information interactions continue using their existing paths.
2. Resolve the offer at panel open and confirm it again when selected. Require a ready Camp campaign with no active expedition or pending result. Check for the saved introduction point by `C01_M01` before checking fresh-start eligibility. If its graph is missing or its saved position fails to resolve, keep the recovery action available so the player can discard it. Fresh entry uses the same committed rescue roster as the story transaction and requires a valid bound graph. [Checkpoint recovery](CampaignPersistence.md#transactions)
3. The `VisualNovel` Camp page is owned by `Camp/GirlSaviorCampPlayerControllerStory.cpp`. It uses the existing modal and input conventions in `PresentModal` and `ResumeCampWalking`. Keep the source panel attached until the reader has loaded its art and built its controls. On a confirmed restart, stage the reader before clearing the old checkpoint. Restore the source panel and keep the exact retry available if verification of that write fails. The reader leaves the Camp pawn and view target in place.
4. Accept first scene input after the opening press is released. Consume the press or release that reveals choices or the final action. Require a fresh activation for a new action. Block movement, Camp interaction and the gameplay Esc path while the scene owns input. On exit, release the closing input before re-enabling Camp actions, restore the viewport and refresh the interaction prompt. In `EndPlay`, clean up bindings and pending work without refocusing the departing world.

## Reader and portrait frame

The Camp controller owns a transient `UGirlSaviorVisualNovelSession` under `Story/`. The session owns the runner, reveal state, visit history, read marks, portrait focus and overlays. A Camp timer ticks the current visit. `UGirlSaviorVisualNovelWidget` builds the native layout, and the saved catalog binds its `/Game/Blueprints/Camp/UI/WBP_VisualNovel` child. The widget projects the read-only view and forwards explicit actions. Its focus revision cancels a held shortcut when the line or overlay changes. Exit clears the timer and unbinds the widget actions.

| Reader action | Behavior |
| --- | --- |
| **Дальше** or Space | Finish revealing the current text first. A separate press can advance an ordinary complete line. Holding the key performs one action. Fully displayed lines add one read mark and one history entry per display. |
| Choice and **Завершить** | Show after full reveal. Focus the first eligible reply or the final action, and allow Tab, Shift+Tab and Enter on the visible focus. Use current visit and line identity with the choice ID. Explicit completion asks for the verified transaction. |
| Auto and skip | Auto waits for full reveal, the prescribed motion and the selected delay. Skip uses committed and current-visit read marks, applies each settled frame and stops at the first unread line. Both disable at a choice or final action. Manual Advance switches to manual mode before processing. |
| History, scene menu, settings, panel hide | Suspend reveal, auto/skip and staging. History lists fully shown lines and the chosen replies from this visit, starting at its newest entries. Esc closes the top surface. Restore the previous usable focus or current primary action in manual mode. For the hidden panel, click or Esc restores the panel alone. |
| Cold resume | Rebuild the settled frame from the resolved line and draft. Present the line in full, with its choices or final action where applicable, and use manual mode. Begin new history at this line. Saving during a transition stores the logical position and restores its settled frame. |

In the scene menu route **Сохранить и вернуться в лагерь**, confirmed discard, retry and completion through the [campaign transactions](CampaignPersistence.md#transactions). For the settings action, open a **Чтение** page inside the scene menu. Create the engine-owned `UGirlSaviorGameUserSettings` in `Source/GirlSavior/Core/GirlSaviorGameUserSettings.h/.cpp` and register it in `Config/DefaultEngine.ini`. Add text speed, instant display, auto delay and reduced motion. Validate preference ranges and save changes immediately in user settings. Step 24 adds the wider settings shell and other sections. [User settings contract](../SaveSystem/Architecture.md#user-settings)

Import the [Hero](../../../Arts/Characters/MainHero-VisualNovel-v1.png) and [Liora](../../../Arts/Characters/Heroines/Liora/Liora-VisualNovel-v1.png) RGBA sprites into `/Game/Art/Textures/Story` as `T_VN_Hero_Default` and `T_VN_Liora_Default`. Check edges on light and dark backgrounds. Use the [illustrated Campfire background](../../../Arts/Visions/VisualNovel/CampVisualNovel-Background-v1.png) as `T_VN_Campfire_Background`. Assign the portraits in `DT_DialogueEmotions` using each speaker's `Default` row. Use this row when the scene leaves `EmotionId` empty.

Place Hero on the left and Liora on the right, with floor-aligned scale pivots and both faces above the lower dialogue panel. Use a stack of wrapping answers above the line. Start with the design's listener scale of 92%, brightness of 82% and 0.16 s focus transition. Reduced motion applies the final framing immediately and keeps name and brightness as speaker cues. Verify the authored composition at both target resolutions and increased UI scale. [Visual rules](../../GameDesign/Mechanics/VisualNovel/VisualNovelSprites.md#фокус-внимания) · [Sprite production](../../GameDesign/Mechanics/VisualNovel/VisualNovelSpriteProduction.md)

## Required skills

- `visual-novel`, `gamedev-ux-designer`, `gamedev-ui-designer` and `gamedev-accessibility-specialist` for reading, input, accessible action order and portrait legibility.
- `ue-ui-umg-slate`, `ue-input-system` and `girlsavior-visual-review` for widgets, modal handoff and rendered verification.
- `ue-importing-content`, `ue-data-assets-tables` and `unreal-engine-skills-for-codex:unreal-mcp` for texture import, saved assets and Editor readback.
