# Support cards at the Table and in combat

The Table explains both abilities before departure. The combat HUD identifies the active and passive effects throughout the run and shows when the next automatic activation can happen. Use the [Expedition Board](../../GameDesign/Mechanics/Camp/ExpeditionBoard.md#подготовка-и-карточки-поддержки) and [Expedition HUD](../../GameDesign/Mechanics/Interface/ExpeditionHUD.md#поддержка-героинь) as the layout and copy sources.

## Required skills

Use `gamedev-ux-designer`, `gamedev-ui-designer`, `gamedev-hud-engineer`, `gamedev-accessibility-specialist`, `ue-ui-umg-slate`, `ue-blueprint-cpp-interop` and `ue-pie-python`. Use `unreal-engine-skills-for-codex:unreal-mcp` for live Widget Blueprint work. Add other relevant skills where needed.

## Table and Camp profile

Modify `UGirlSaviorCampPreparationWidget` and `UGirlSaviorCampHeroineInfoWidget` in `Camp/GirlSaviorCampWidgets.*`. Update their existing `WBP_CampPreparation` and `WBP_CampHeroineInfo` assets under `/Game/Blueprints/Camp/UI`. Use a native `FGirlSaviorHeroineCardView` with heroine ID, portrait, name, role, active/passive lines, and selection status. Each line contains ability ID, icon, localized name, rank, description and formatted parameter text. Build it from the pair of validated definitions and `BuildDetailsText`. Reuse that projection for the existing Camp heroine profile.

| Control | Content and behavior |
| --- | --- |
| Roster | List rescued heroines in authored order. Each card has a portrait, name, role and the two icon/name/rank lines with explicit «Активная» and «Пассивная» labels. Selecting a card reveals details. If none are rescued, show «Спасите героиню, чтобы открыть поддержку. Сейчас можно отправиться без поддержки». |
| Details | Show both names, icons, rank and tunable rule text. Actives show trigger, damage or mitigation, relevant target range, duration and cooldown. Passives explain what changes and when. Mark active abilities as automatic. |
| Slots | Show two fixed positions. An empty slot reads «Свободно». Each filled slot shows portrait, heroine name, both ability names and an «Убрать» control with the slot in its accessible label. |
| Selection | Click or focus and confirm a roster card, then confirm a slot. A filled slot can be replaced. Selecting a heroine already in support highlights and moves focus to her current slot, with the other assignment unavailable. Removing a heroine clears only that slot. Change highlights, visible label and accessibility text together. |
| Depart and back | Preserve the existing mission, confirmed weapon summary and modal navigation. «Отправиться» is available with zero, one or two valid heroines under the same mission, weapons and travel rules. Esc from preparation returns to missions. Closing the Table discards the draft. Return from weapon editing restores the opening screen and logical focus. |

Use UMG boxes for the two columns, wrap details, give the roster and details scroll space when necessary, and keep opening/back/launch controls outside the scroll area. Give the selected card and keyboard focus different shapes or outlines. Update the native fallback and authored `BindWidget` paths together. Keep modal E, Esc, mouse clicks and existing keyboard traversal. The HUD consumes no new inputs or focus. Check the existing DPI scale in windowed 1280 × 720 and 1920 × 1080 with the longest Russian ability names visible.

## Expedition HUD

Add a native `UGirlSaviorSupportHUDCardWidget` and `WBP_SupportHUDCard` under `/Game/Blueprints/Combat/UI`. Compose it in the existing `UGirlSaviorCombatHUD` / `WBP_CombatHUD` lower right, below the loot feed. Render cards in slot order and collapse unused cards and the empty stack. Use an outer right-edge vertical box and compact rows inside each card. Put the portrait and name first. Give the active icon and time the strongest emphasis, with the passive icon and name always visible beneath it. Keep the existing upper-right mission and interaction, loot feed and vitals, and leave the aim and attack warning region clear.

```text
[Лиора]   [разряд] Активная · Цепная молния    7 с
          [искра]  Пассивная · Статический след

[Сайра]   [печать] Активная · Печать хранительницы    13 с
                    Действует
          [кольцо] Пассивная · Барьер путника
```

| State | Display and owner |
| --- | --- |
| Before combat becomes eligible | Active icon, name and «До начала боя». Passive line remains visible. Encounter state controls this label. |
| Ready | Full active icon with «Ждёт цели» for lightning and turret or «Ждёт ранения» for the seal. Support snapshot supplies the enum. |
| Activated | Brief portrait accent, with an outline change, begins once per accepted activation sequence. Start drawing cooldown immediately. |
| Cooling down | Dim active icon. Render remaining fraction as a radial fill and show `ceil(max(0, EndGameTimeSeconds − Now))` seconds. Persistent «Действует» is independent of cooldown. Turret placement and seal show it through their confirmed end or cancellation. Lightning uses only the activation accent. |
| Passive | Always display type, icon and name. Liora's slow appears on affected enemies. Ida's cadence reads in weapon feedback. The combined barrier group stays visible while its cap exists. Below it, the HUD shows Saira's remaining recovery seconds while her reserve is incomplete and waiting. It reads `UGirlSaviorSupportRun::GetBarrierRechargeEndsAt()` on bind and on change, then uses the existing 0.1 s game-time refresh. |
| Extraction save modal | Hide the stack and reserve countdown while the modal is visible. If combat resumes, reread the existing support snapshot. |
| Close/recovery | Collapse the support stack and reserve countdown synchronously with closure. Results and pause keep their current focus owners. |

Expose a read-only `FGirlSaviorSupportSlotView` in `Support/GirlSaviorSupportTypes.h` with the occupied slot index, identity and card text/icons, ready condition, cooldown start/end in game time, activation sequence and `bActiveEffectRunning`. `UGirlSaviorSupportRun::BuildSlotViews()` returns ordered value copies. Publish `OnSupportStateChanged` on activation, expiry, interruption, attach, rebind and close. `AGirlSaviorCombatEncounter` supplies initial/empty state and a forwarded change notification so HUD creation can occur before or after support setup. Subscribe before applying the first snapshot, and unbind on encounter replacement and widget destruction.

For the radial fill, use a UI-domain material with one progress scalar on the active image or overlay. Use a single lightweight HUD refresh at up to 10 Hz while at least one cooldown is visible. Read game time and update the material and changed numbers without rebuilding cards. Keep presentation deadlines out of widget state except as read-only snapshot data. Ordinary pause freezes the display through the same game clock. A simple test can assert the view and displayed numbers, but PIE must still verify wrapping, focus, simultaneous loot and alerts, and visual identification in a real fight. [GS-019](../../OpenItems/GS-019-CampInteractionPlaytest.md) · [GS-024](../../OpenItems/GS-024-ExpeditionHUDPlaytest.md)
