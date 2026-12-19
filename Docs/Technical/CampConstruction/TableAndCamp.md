# Expedition Table and Camp presentation

[Implementation plan](ImplementationPlan.md) · [Buildings mockup](../../../Arts/Archive/Visions/Interface/Camp/CampConstruction-Interface-v1.png) · [Table design](../../GameDesign/Mechanics/Camp/ExpeditionBoard.md#отклик-и-фокус)

## Interaction and feedback

Keep the saved entry point `E → AGirlSaviorExpeditionTable::Interact → AGirlSaviorCampPlayerController::OpenExpeditionTable → WBP_CampPreparation`. Add «Постройки» next to «Вылазки» on the Table’s mission view. Use a sibling `EGirlSaviorCampPage::Buildings` presented by the existing root widget. Leave the established Missions → Preparation → Weapon Loadout navigation and input context in use.

- Enter Buildings from Missions. Keep the inspected mission, preparation draft and support selection. Select the first offer on first visit. On returning to Missions restore the inspected card and focus. Reopening the Table from Camp starts through the usual entry point.
- Display both offers and the selected work’s current and target levels, the cost, exact shortage or remaining material, eligibility, immediate effect and a clear next action. Built offers remain readable and report the purchased level. Show a named material and numeric deficit in text as well as a visual distinction. Use localized `FText` and a visible focus treatment.
- Use a labelled purchase confirmation from the selected offer details, for example «Подтвердить постройку». Refresh the quote after any rejection with updated data. While confirming, disable submission and guard entry points against repeated clicks or held keys. Use the same frozen request for «Повторить проверку» after a recoverable failure. While a write is uncertain, allow safe navigation and keep the retry reachable from Buildings. Show the explanation and keep conflicting mutation and expedition launch unavailable until reconciliation. Keep the existing campaign recovery and quit paths reachable.
- For verified success, refresh both cards, show the successful purchase and update the related Camp site. Move focus to the selected card or another reachable action when the confirmation button becomes disabled. Support mouse, Tab and Enter. Let Esc or «Назад» close the active Table surface and restore walking through the current modal controller. Verify that switching tabs or leaving the quote before confirmation spends nothing.
- Preserve the priority of pending results, recovery and an active checkpoint’s Continue page. Buildings is available on regular Table visits after those entry conditions are resolved. Reject stale actions from a dismissed widget, old Camp world or changed campaign.

## Saved map and assets

The graybox bindings below describe Step 19 and the isolated CampPrototype fixture. [Steps 71–74](../Roadmap/CampObjects.md#implementation-and-review) replace them in the streamed Camp. The catalog, Table-to-site reference, transaction and UI paths remain shared.

Paths are Unreal package paths or relative to `GirlSavior/Source/GirlSavior/`.

| Target | Work |
| --- | --- |
| `Camp/GirlSaviorCampPlayerController.h/.cpp` and new `Camp/GirlSaviorCampPlayerControllerConstruction.cpp` | Own Buildings navigation, selected stable building ID, quote, confirmation and retry. Bind once per Table visit. Unbind on reset or teardown. Keep retry intent tied to its campaign across closing the tab. Clear stale selections on profile change. |
| `Camp/GirlSaviorCampWidgets.h/.cpp` and `/Game/Blueprints/Camp/UI/WBP_CampPreparation` | Add Buildings presentation, actions and focus in the native widget fallback and the active saved widget contract. Widgets receive a read-only view and send stable selections or confirmation to the controller. |
| `Camp/GirlSaviorExpeditionTable.h/.cpp` and `/Game/Blueprints/Camp/BP_ExpeditionTable` | Add visible Table I/II presentation with an attached graybox detail and level label. Retain the saved catalog, existing interaction ID, reach and collision. |
| New `Camp/GirlSaviorLivingShelterSite.h/.cpp` and `/Game/Blueprints/Camp/BP_LivingShelterSite` | Author a scenery actor with a reserved marker and a built graybox canopy. Provide a saved, explicitly assigned site reference on the Camp Table. The actor applies the level idempotently and owns its visibility and collision state. |
| `/Game/Maps/TestMaps/CampPrototype` | Use the existing marked shelter plot, clear its path from the Table and keep the Campfire, workshop and heroine interactions reachable. Assign the site to the saved Table instance and keep the starting Table I and reserved plot recognizable. |
| `Camp/GirlSaviorCampPlayerControllerResults.cpp` | Refresh through Camp arrival after campaign load and any pending-write reconciliation. Follow that path after accepted recovery or results acknowledgement when control returns to Camp. Use the same refresh after verified purchase and when a prior write is found during Table entry. |

Use the committed level snapshot as the only source for visuals. A site with failed binding or an unavailable snapshot shows a safe default and a diagnostic. In the actual playable Camp, validate both bindings before offering purchase so a broken asset cannot take payment without showing the result. A saved level remains valid if a later visual asset is broken. The Table and shelter only toggle the decorative pieces attached to their own actors. Reopen the map in a fresh Editor process and verify references, site location, level variants, navigation and active widget. Read both states in cooked content during 19D.

## Implementation steps

- [x] Extend `Tests/CampPIEAcceptance.cpp` with `CampConstruction` scenarios for the saved Table. Assert both tab views, draft retention, missing-resource and owned states, Back/Esc behavior, keyboard focus and duplicate submission handling.
- [x] Wire the widget and both Camp sites. Read back the saved map and widget in a fresh Editor process. Verify the authored collision settings, the default and built pieces, and the Table approach in PIE.
- [x] Exercise the normal E interaction, purchase feedback, a write failure and retry, mouse and keyboard confirmation, and cold reopen in rendered PIE. Run the broader economy and cooked checks in [19D](Verification.md).

[19C execution record](Acceptance.md#19c-buildings-tab-and-camp-presentation)

## Required skills

- `ue-ui-umg-slate`, `gamedev-ux-designer`, `gamedev-accessibility-specialist` and `girlsavior-ui-polish` for implementing and reviewing the new tab.
- `ue-actor-component-architecture` and `ue-blueprint-cpp-interop` for authored sites and lifecycle. Use `unreal-engine-skills-for-codex:unreal-mcp` if authoring or checking through a live Editor connection.
- `ue-pie-python` and `ue-testing-debugging` for rendered input, widget and saved-world checks.
- Assign player-facing implementation to the project’s [`unreal-ui-ux` role](../../../AGENTS.md#visual-production-in-blender-and-unreal).
