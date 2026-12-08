# Pause and story

## Widget and focus

Use native UMG under `Core/UI/`. `UGirlSaviorSessionMenuWidget` displays Main Menu and can drive shared pause actions. Extend `UGirlSaviorCampPauseMenuWidget` compatibly in `Camp/GirlSaviorExpeditionResultsWidget.{h,cpp}` for current pause users and recovery screens. Keep the existing retry, primary and Back delegates available for saved subclasses and calls. The owning controller or HUD supplies a title, status, verified checkpoint label and enabled actions. Menu buttons invoke owner delegates. After opening or returning, focus the chosen action. Confirmation starts with Cancel. Wrap or scroll long text while keeping the main action and Cancel visible. Keep navigation keyboard-accessible and handle Escape at the active layer without a time-based input lock.

## Camp and expedition ownership

- `Camp/GirlSaviorCampPlayerController{,Results}.cpp` opens pause from walking or a visible expedition report. The current object panel owns the first Escape. Retain the report's focus and scroll position when pausing, leaving settings or returning to it. Verify the campaign's confirmed state or an outstanding write before leaving Camp. Preserve any unread result through the next Main Menu Continue.
- `Encounters/GirlSaviorExpeditionCheckpointRuntime.cpp` and `GirlSaviorCombatHUD.{h,cpp}` retain the current pause owner, held restore, retry and return-to-Camp recovery. Add Main Menu and Quit confirmations naming the last verified marker. Check the latest confirmed state and leave without capturing a new checkpoint, clearing the active run or settling rewards. Loading the menu releases the old transient session through world teardown. Cancel returns to the same paused place. Resuming releases only this pause owner's hold.
- Keep Settings in the pause layer. Exiting Settings restores focus to its action. Preserve modal input ownership if travel is rejected.

## Story resume and direct exit

Modify `Camp/GirlSaviorCampPlayerControllerStory.cpp`, Camp arrival, `Story/GirlSaviorVisualNovel{View.h,Widget.cpp}`, and the story write path in the save subsystem. Keep existing Camp save and authored deferral semantics. Add Save and Exit to Main Menu and Save and Quit. Carry the exact destination through replacement confirmation, write failure and retry. A direct exit commits `Story` with its checkpoint and read flags even when the saved line itself did not change.

On Camp arrival, pending results take precedence. For a verified `Story` destination, resume the saved scene through the existing visual novel session validation, restore the meeting location and use the existing checkpoint recovery path for unavailable content. Keep `Story` while the reader is open, including after a cold start. Returning, discarding, completing or deferring writes `Camp` as part of the corresponding existing transaction. Admit a story write from `Story` only for its saved owning scene. Validate destination in the codec and keep older schema semantics. The VN Settings action opens the shared settings with Reading selected and returns to the scene menu.

## Required skills

- `gamedev-ux-designer`, `gamedev-ui-designer`, `gamedev-accessibility-specialist` and `ue-ui-umg-slate` for hierarchy, focus and narrow-window controls.
- `visual-novel` and `ue-serialization-savegames` for the reader, guarded saves and line restoration.
- `ue-gameplay-framework` and `ue-pie-python` for modal ownership, travel and rendered input checks.
