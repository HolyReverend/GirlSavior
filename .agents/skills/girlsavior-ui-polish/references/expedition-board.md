# Worked example: Expedition Board

This is a candidate polish pass for future work. The [Board design](../../../../Docs/GameDesign/Mechanics/Camp/ExpeditionBoard.md), [technical card contract](../../../../Docs/Technical/WeaponExpeditions/ExpeditionTable.md), and [GS-019 playtest](../../../../Docs/OpenItems/GS-019-CampInteractionPlaytest.md) own the actual behavior.

**Player task.** At the Camp table, compare two missions, inspect the selected mission's details, prepare support and weapons, then return to the mission list or leave the Board. A quiet matte panel and restrained bronze detail can frame the information. Keep the mission name, availability, and next action easy to find at a glance. [Camp interface direction](../../../../Docs/GameDesign/VisualDirection.md#интерфейс-лагеря)

| Moment | Candidate presentation | Expected behavior |
| --- | --- | --- |
| Move keyboard focus or sweep the list with the mouse | Give the current control a clear shape cue immediately. Keep highlights local and rows stable. | Focus, hover, and the selected mission remain distinguishable. Details follow the Board's selection rules. |
| Select a mission or inspect a locked one | Keep a persistent selection indicator. Put any lock reason next to the relevant action. | Both kinds of cards can be inspected where specified. A locked mission cannot proceed to preparation. |
| Activate **Настроить вылазку** | A short press state acknowledges input. A brief transition on accepted activation can connect the list and preparation screens. | Focus is usable on arrival. The expedition still starts through **Отправиться**. |
| Press Esc during or after the preparation transition | Let the existing back action interrupt the cosmetic motion and settle in the returned screen. | The list shows the prior selection with appropriate focus. Changing mission within the open Board preserves the support draft. |
| Return from **Набор оружия**, then close and reopen the Board | Restore focus to the appropriate control on return. Let closing the Board hand control back to Camp movement. | Closing the Board clears the transient support draft. Confirmed weapon choices persist according to the existing contract. |

**Future PIE check.** Open the saved Board with E. At 1280 × 720 and 1920 × 1080, compare the same states at rest and in motion. Sweep the pointer, move keyboard focus rapidly, activate preparation, press Esc before the transition ends, and repeat. Check locked-card details, long Russian labels, return from the weapon editor, and the difference between going back one screen and closing the Board. Check draft and confirmed state after reopening. Repeat with sound muted.
