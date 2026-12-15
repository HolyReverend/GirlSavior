# Campaign and Continue

This page describes the current destination checks. The [seamless transition plan](../SeamlessExpeditions/ImplementationPlan.md) owns the planned Continue routing to the last confirmed Camp context or active checkpoint.

## Campaign storage

Modify `Save/GirlSaviorCampaignSaveSubsystem.{h,cpp}`, `Save/GirlSaviorCampaignSaveCodec.{h,cpp}` and `Save/GirlSaviorCampaignSaveGame.h` under `GirlSavior/Source/GirlSavior/`. Extend `Tests/CampaignSaveTests.cpp` using its isolated bank fixture. Follow the [reset storage contract](../SaveSystem/Storage.md#starting-a-new-campaign).

1. Use `EnsureCampaignLoaded` for verified banks, legacy import and explicit recovery. Its implicit Camp state at generation zero is a read-only menu outcome with no Continue. A present damaged, future, unavailable, or unrelated conflicting bank blocks replacement. Confirm an existing bank recovery with its exact offer before evaluating destinations.
2. Add `TryStartNewCampaign(const UDataTable&, FGuid ExpectedCampaignId, int64 ExpectedGeneration, FText& OutError)`. The first boot starts immediately and commits generation 1 before opening Camp. An existing profile shows confirmation and supplies the advertised identity and generation. An outdated confirmation fails in place. Replace with a fresh ID and default state, retain the explicit Development weapon-fixture convention, and leave the user settings file alone.
3. Use a schema 17 envelope with the existing header and an optional `ReplacedCampaignId` in the checksummed SaveGame payload. Only the initial replacement record has this field. Select a newer different ID only if it explicitly replaces the older ID at the immediately following generation. Retain the conflict result for unrelated banks. Validate v1–16 by their existing rules.
4. Reuse staged write and exact read-back reconciliation. Skip transferring old history and prepared migration pages to the fresh candidate. After the first verified replacement, mirror its exact bytes to the old slot before reporting success. Recognize an exact completed mirror after an uncertain I/O result. On cold load of an interrupted reset, complete the mirror under the namespace lease. Honor the existing recovery offer for a damaged or unavailable companion when the latest generation cannot be proven. Block other writes during an incomplete reset.
5. Test generation zero with no file, first start with a verified bank, stale confirmation, first write failure, mirror interruption/restart, unrelated mixed IDs, and a successful reset followed by damage to one copy. Check that the old ID and campaign rewards never reappear after successful replacement.

## Destination admission

Create `Core/GirlSaviorMainMenu.{h,cpp}` for the map GameMode and controller. Add `Content/Maps/MainMenu.umap` and wire its World Settings to `AGirlSaviorMainMenuGameMode`. Add it to the cook list in `DefaultGame.ini` and set `GameDefaultMap` in `DefaultEngine.ini`. Keep `EditorStartupMap` unchanged. The GameMode uses `AGirlSaviorMainMenuPlayerController` and no gameplay pawn. Load `/Game/Data/DataAssets/Camp/DA_CampPrototype.DA_CampPrototype` for the real Camp map, weapon table, expedition catalog and scene titles. Reuse existing menu audio and art assets where they are already integrated.

The controller passes the verified destination or reason to `UGirlSaviorSessionMenuWidget`. Camp displays `Лагерь` or `Лагерь · Итоги вылазки`. Expedition displays the authored mission and `GirlSavior::CampUI::GetCheckpointLabel`. Story uses the catalog's scene title. Capture campaign ID and generation with the preview and revalidate on click. Disable duplicate actions until dispatch resolves. On synchronous or surviving-origin engine travel failure, clear the gate and show the error. During recovery show an actionable offer only for a verified recoverable bank.

- Camp opens the authored map and uses `AGirlSaviorCampPlayerController::ResolveCampArrival`. Pending results keep the saved report, credited warehouse entries and run identity. The report stays pending until acknowledgement.
- Expedition opens directly through `UGirlSaviorExpeditionSessionSubsystem::RequestResume` with the verified campaign, generation and run IDs. Admit the known Main Menu map in the existing origin validation. Keep `Launch.CampMap` as authored. Bind the existing failure signal. Keep the existing paused readiness handshake and Camp fallback.
- Story opens the authored Camp map with the saved story destination. The route and validation are defined in [Pause and story](PauseAndStory.md#story-resume-and-direct-exit).

## Required skills

- `ue-serialization-savegames` for the transaction and old-schema behavior.
- `ue-gameplay-framework` and `ue-world-level-streaming` for map admission and travel.
- `unreal-engine-skills-for-codex:unreal-mcp` for saved map setup and readback.
- `ue-testing-debugging` and `ue-run-tests` for isolated bank and destination cases.
