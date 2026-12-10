# Step 27 execution record

**State** — Accepted by the player on 2026-12-10.

The starting revision is `a8e58e1`. Existing changes in art, Blender work and
design documentation were visible before planning. The user authorized both
the technical plan and its implementation. The primary owns integration.
Three bounded read-only investigations covered authored assets, campaign
ownership, and the Win64 cook policy. An independent review covered
replacement scenarios and all campaign admission and write boundaries.

| Pass | Status | Evidence |
| --- | --- | --- |
| 27A · Authored content | Saved and verified | [Final source and clone readback](../../../GirlSavior/Saved/FixedTestExpedition/27/Assets/FinalReadback/Result.json) |
| 27B · Table and admission | Verified in PIE | [Final Automation](../../../GirlSavior/Saved/FixedTestExpedition/27/FinalAutomation/index.json) · [Raw entry rejection](../../../GirlSavior/Saved/FixedTestExpedition/27/RawTravel/Result.json) |
| 27C · Save isolation | Verified for checkpoints and both exits | [Final Automation](../../../GirlSavior/Saved/FixedTestExpedition/27/FinalAutomation/index.json) · [PIE campaign comparison](../../../GirlSavior/Saved/FixedTestExpedition/27/QA/RenderedComparison.json) · [Packaged campaign comparison](../../../GirlSavior/Saved/FixedTestExpedition/27/QA/Win64Evidence.json) |
| 27D · PIE, packages and acceptance | Accepted by the player | [Win64 packages](#win64-packages) · [Runtime verification](#runtime-verification) · [Player verdict](#player-verdict) |

The readback first failed because the two test packages were missing. The
authoring pass saved only the dedicated packages. Fresh readback found 150
matching actors, 13 rooms and 13 connections. The two maps had the same
wave settings, enemy classes, spawn slots, portal phase profile and authored
exit and gate bindings. The cloned definition and route use the new mission ID.

The focused Automation run first failed to resolve the test definition and
proved that an ordinary campaign could accept a checkpoint with the reserved
ID and an existing map. The initial solution passed all 241 Editor tests
before the review changes. The build uncovered two existing `EType`
collisions when Unreal regrouped its Unity sources. The fix uses the actual
selection profile type in both files. The [existing Unity guidance](../Lessons/CodeAndSavedAssets.md#moving-c-ownership-while-preserving-saved-assets)
covers this failure.

The final Editor build succeeded. Final Automation passed all 241 tests,
including 13 with warnings and no failed or unfinished tests. The review
prompted explicit checks for a legacy Camp definition using the reserved ID,
foreign legacy weapon credits, and a copied authored reconnaissance route
before Table II. In direct-start PIE the dedicated map entered recovery with no
token and with an arbitrary token. The Camp-origin early witness reached the
ordinary results screen with the temporary result and preserved the origin
campaign ID and generation through acknowledgement.

## Win64 packages

The Development cook used the explicit `DevelopmentCook` profile and saved
both dedicated assets. The cook commandlet exited 0 before UAT hit the
installed Engine staging-manifest permission boundary. A separate archive
using that verified cook exited 0. The final wrapper runs UBT directly and
keeps the pak request in the archive phase. The Shipping cook with the
default policy and its separate archive both exited 0.

Both archive inventories contain Main Menu, Camp, the campaign Liora
definition, its authored route and generated shell, and the shared rescue
wave asset. Only the Development archive contains the test definition and
map. The inventory includes SHA-256 fingerprints of the executables and
containers. [Development inventory](../../../GirlSavior/Saved/FixedTestExpedition/27/Package06/DevelopmentInventory/Inventory.json) ·
[Shipping inventory](../../../GirlSavior/Saved/FixedTestExpedition/27/Package06/ShippingInventory/Inventory.json)

The compiled test definition path was present in the Development executable
and absent from Shipping. [Executable check](../../../GirlSavior/Saved/FixedTestExpedition/27/Package06/ExecutableTestPath.json)

## Runtime verification

Rendered PIE and the archived Win64 Development executable opened the
ordinary Camp Table and launched the dedicated route. Both environments
completed an early exit with the rescue untouched on a fresh fixture, and a
final exit on a campaign with Liora already rescued. Both showed and
acknowledged one test result. In the final scenario the new test checkpoint
recorded its own mission and run IDs. Both ordinary campaign bank hashes
matched the baseline before departure, inside the clone and after returning.
The canonical authored rescue ran through the same Table in the rendered
Editor control. Its 24 route leg, room, wave-profile and revisit samples
matched the clone's final witness. [PIE comparison](../../../GirlSavior/Saved/FixedTestExpedition/27/QA/RenderedComparison.json) ·
[Win64 comparison](../../../GirlSavior/Saved/FixedTestExpedition/27/QA/Win64Evidence.json)

A separate rendered PIE process launched the card without a test-card flag.
The existing preparation displayed a starter pistol and empty support slots.
Leaving through the checkpoint pause returned to Camp with no result. The
second departure ended in defeat, automatically returned to Camp and showed
one result for acknowledgement. The same process admitted a third test run.
All three run IDs differed and both ordinary save banks kept their hashes.
[Lifecycle verdict](../../../GirlSavior/Saved/FixedTestExpedition/27/QA/PIEHostTableLifecycleFinal/Verdict.json) ·
[Card](../../../GirlSavior/Saved/FixedTestExpedition/27/QA/PIEHostTableLifecycleFinal/NonTerminalCard.png) ·
[Preparation](../../../GirlSavior/Saved/FixedTestExpedition/27/QA/PIEHostTableLifecycleFinal/NonTerminalPreparation.png) ·
[Defeat results](../../../GirlSavior/Saved/FixedTestExpedition/27/QA/PIEHostTableLifecycleFinal/DefeatCampResult.png)

Win64 read the rescued-Liora fixture created in PIE and preserved its ID,
generation, roster and bank bytes. It logged tagged text read errors for
historical loot labels. The existing [cross-target serialization note](../Lessons/CampaignStorage.md#preserving-the-commit-boundary-during-failures)
applies to that fixture. A cold Win64 process used the campaign's normal
Continue action through the Main Menu widget binding and returned to Camp.
The two banks copied from the completed test fixture retained their hashes
and the process exited 0. Another cold process reopened a retained ordinary
Win64 Liora checkpoint twice through the same Main Menu flow. Its saved run,
entry marker and bank hash were preserved.
[Camp Continue](../../../GirlSavior/Saved/FixedTestExpedition/27/QA/Win64ColdAfterFixedTest/Verdict.json) ·
[Ordinary checkpoint Continue](../../../GirlSavior/Saved/FixedTestExpedition/27/QA/Win64ColdOrdinaryCheckpoint/Verdict.json)

The Shipping binary ran without rendering under `NullRHI` and also opened
a game window in the host session. The sandboxed rendering attempts ended
before a window was available. The host UI check did not reach the Table or
observe the ordinary rescue departure. The archive inventories and reserved
mission admission checks are recorded independently of that walkthrough.
[Host startup](../../../GirlSavior/Saved/FixedTestExpedition/27/ShippingUI/Host-20261210-102116/PrimaryProcessCheck.json)

## Player verdict

On 2026-12-10 the player reported that both Win64 Development profiles
(a fresh campaign and a campaign with Liora rescued) and the Shipping build
worked, and explicitly accepted step 27. The [playable baseline](../Roadmap/PlayableBaseline.md#step-27)
now includes this step.

## Acceptance cleanup

Removed Step 27's Win64 Development and Shipping archives, cook and staging
copies, generated intermediates, build and shader caches, and the three
acceptance launchers. The cleanup included superseded attempts and reclaimed
7.17 GiB. Retained the archive inventories and fingerprints, logs, test
reports, captures and save fixtures, including the player's isolated saves.
[Cleanup record](../../../GirlSavior/Saved/FixedTestExpedition/27/AcceptanceCleanup.json)
