# Shared user settings

Use `UGirlSaviorGameUserSettings` in `Core/GirlSaviorGameUserSettings.{h,cpp}` as the persistence and application owner. `Core/UI/GirlSaviorUserSettingsWidget.{h,cpp}` displays and changes those values. Use the same widget from all four contexts. Load Reading immediately when entering from the visual novel and retain the other callers' originating focus. Use the existing `FGirlSaviorVisualNovelReadingOptions` and its getters and setters.

| Section | Behavior |
| --- | --- |
| Screen | Windowed, borderless and fullscreen. Show supported resolutions only for applicable modes. Frame limits include uncapped. Low, Medium, High and Maximum map to initial Unreal quality tiers. Keep gameplay rules and native render scale independent. |
| Sound | Overall, music and SFX are clamped to 0–100%, observed by playback, effective immediately and saved. Route current sound effects and make the music path available to step 108. |
| Controls | Show effective keyboard/mouse bindings. Stage changes for movement, fire, dash, interaction, bag and active upgrades. Validate conflicts against effective bindings, including reserved Escape. Apply through the existing Enhanced Input contexts without modifying saved input assets. Preserve modifiers, triggers and unaffected alternative keys. The gold ability currently activates automatically. The proposed Q binding requires a gameplay action before it can appear here. |
| Reading | Use existing text speed, auto delay, instant text and reduced motion. Apply and save immediately. |

For video, stage the proposed mode and resolution. Preview with `ApplyResolutionSettings` without saving. Retain the previous mode and resolution. Use a 15-second core ticker deadline that proceeds during pause. Confirm saves only the applied value. Cancel, Escape, timeout or owner removal rolls back. While preview is active, isolate other saves from the preview. Section reset uses the same apply or preview boundary as an ordinary edit. Bindings and settings use separate config from campaign data and survive New Game.

Check video cancellation during paused play, confirmed video after process restart, reconfigured controls in both Camp and expedition, and preservation of settings across a two-bank campaign reset.

Measure the calling game's viewport before preview, after resize and after rollback. In UE 5.9 the floating PIE window can retain its dimensions even when the console reports the restored resolution. Confirm physical mode and size in a rendered standalone executable while the world remains paused. [Win64 verification](Verification.md)

## Required skills

- `ue-ui-umg-slate` and `gamedev-accessibility-specialist` for settings navigation, focus and feedback.
- `ue-input-system` for mapping contexts and conflict handling.
- `ue-audio-system` for persisted gains and class routing.
- `ue-pie-python` and `ue-testing-debugging` for rendered and functional checks.
