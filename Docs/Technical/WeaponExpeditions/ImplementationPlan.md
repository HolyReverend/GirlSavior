# Weapon expeditions implementation plan

> This page describes the earlier playable design and its checks. The current design removes regional unlocks and uses four shared Camp paths. [Current design](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md).

**Goal** — From the Camp table, launch either of two three-room searches, pick up its weapon, and extract to unlock that weapon for the next loadout.

**Architecture** — An expedition catalog lists individual definitions. Each definition orders authored rooms and references a map and a reward. The existing Camp, combat, travel and weapon systems retain their gameplay responsibilities. The route actor supplies room gating and run-local pickup state.

**Stack** — Unreal Engine 5.9, the existing GirlSavior runtime module, C++, UMG, Enhanced Input, Data Assets and the current weapon SaveGame profile.

**Specification** — [Architecture and data](ExpeditionArchitecture.md), [Expedition Table](ExpeditionTable.md), [routes and extraction](RouteAndReward.md).

**Status** — E1 and the E2 runtime are implemented and technically verified. E3 authors the catalog entries, cards and maps and runs the full route acceptance matrix.

## Global constraints

- Use the project naming rules. New gameplay classes and Blueprints use names without `Prototype`. Existing fixture package names in this plan identify assets already in the project.
- Build on the shared `DT_Weapons`, existing Camp support pair, combat pawn, camera, HUD, fire controller and travel handshake.
- A clean profile starts with the pistol. Gear found in the route becomes owned after successful extraction. Preserve three ordered slots and their exact contents at every save and map boundary.
- Save and test changes to `DA_CampPrototype`, table widget defaults, encounters and configured maps through normal project entry points. Refresh [current architecture](../Architecture.md) after the new wiring is verified.

## E1 — Definitions, resolver and profile write

**Files** — Create `Expeditions/GirlSaviorExpeditionDefinition.*` and `Expeditions/GirlSaviorExpeditionCatalog.*`. Update `Camp/GirlSaviorCampDefinition.*`, `Camp/GirlSaviorCampPreparation.*`, and `Weapons/GirlSaviorWeaponProfileSubsystem.*`. These paths are relative to `GirlSavior/Source/GirlSavior/`.

- [x] Implement the spec types and the Camp resolver. Validate support independently of mission content and check both support IDs at launch. Exercise the legacy fallback using the saved Camp asset.
- [x] Implement mission selection without mutating support. Use the resolver for the launch draft and expose ordered mission IDs for E3 card construction. Add `GirlSavior.Expeditions.Catalog` coverage for ordered listing, duplicate and absent IDs, a valid sibling beside a broken entry, invalid rows, tables and world references, and legacy fallback. Verify assigned empty lists and support retention after a mission switch.
- [x] Implement the shared profile transaction and `TryUnlockWeapon`. Extend `GirlSavior.Weapons.Profile` to check default ownership, failed writes, durable unlocks with an empty slot 1 and preserved slots 2–3, repeated unlocks, invalid rows, future schema and test storage isolation.
- [x] Build Development Editor and run both prefixes in the full `GirlSavior.` suite.

### E1 execution record · 2026-11-28

Baseline `4a4c162` on `main` had an untracked `Archive/`. E1 adds the native catalog and definition types, resolver, selection and weapon profile transaction. Camp still loads the saved legacy mission. The actual search content and launch support belong to E2 and E3.

| Check | Result |
| --- | --- |
| Build with new tests before the code | Expected compile failure for the missing catalog header and `TryUnlockWeapon`. `Saved/WeaponExpeditions/E1/RedBuild.log`. |
| Win64 Development Editor | Passed. `Saved/WeaponExpeditions/E1/DevelopmentEditor.log`. |
| `Automation RunTests GirlSavior.` | 28/28 passed, including both catalog tests, all four profile tests and the saved Camp preparation and session regressions. `Saved/WeaponExpeditions/E1/AutomationFinal.log`. Two startup `Condition failed` diagnostics appeared before the suite and also occur in the previous Editor log. |
| Independent source review | No blocking findings. Renamed the existing table prerequisites check to make its limited purpose explicit. |
| Full route playthrough and package | Pending E2 and E3. |

## E2 — Travel, scene binding and extraction

**Files** — Update `Expeditions/GirlSaviorExpeditionLaunch.h`, `GirlSaviorExpeditionSessionSubsystem.*`, the combat encounter and wave implementation under `Encounters/`, enemy death under `Enemies/`, `Core/GirlSaviorPlayerController.*`, and the existing combat HUD and outcome widgets. Create the route and point files named in [Route and reward](RouteAndReward.md). Add the expedition interaction input context and update the player controller defaults.

- [x] Resolve the selected definition, snapshot the launch data and guard the expected world and run. Test both destination packages, rejected claims, stale or owned selections, retry after write failure and idempotent extraction. Verify synchronous dispatch failure in automation and separate surviving-origin and engine-fallback recovery in PIE.
- [x] Bind authored rooms, points and doors against the selected spec. Track confirmed enemy deaths and verify that a living, bound hero needs to be in reach and have clear sight to interact.
- [x] Resolve pickup and extraction in the encounter. Present the incomplete early exit, extracted and lost weapon outcomes, and retryable write failures in the existing HUD. Verify the late-frame lethal priority and leave the two authored map playthroughs to E3.
- [x] Build Development Editor and run `GirlSavior.` with isolated test storage for profile writes. Keep the legacy recovery probe on a transient catalog copy. The E3 playable-map probes select by mission ID via the Camp controller.
- [x] Add the non-Shipping `-GirlSaviorLegacyCombatRoute` option for the existing Camp and all-weapons regression probes. Keep the catalog override separate from profile selection.

### E2 execution record · 2026-11-28

Baseline `4a4c162` included the local E1 changes, a documentation roadmap and an untracked `Archive/`. The two new actors work from a selected mission snapshot. The current saved Camp catalog still opens the legacy mission. E3 creates the two weapon-search maps and cards and assigns their assets in Camp.

| Check | Result |
| --- | --- |
| Win64 Development Editor | Passed. `Saved/WeaponExpeditions/E2/DevelopmentEditor.log`. |
| Full native suite | 30/30 passed, including both new session and route checks and the existing Camp and combat tests. `Saved/WeaponExpeditions/E2/AutomationVerified.log`. |
| Saved Enhanced Input assets | Reloaded `BP_PlayerController` and `IMC_ExpeditionInteraction` in a fresh editor process. Confirmed the E mapping and both controller defaults. `Saved/WeaponExpeditions/E2/VerifyInput.log`. |
| Travel and legacy direct start in PIE | Surviving origin 13/13, engine fallback 12/12, direct route and Retry 4/4. `PIE_SurvivingOrigin.log`, `PIE_Fallback.log` and `PIE_Direct.log` in the E2 evidence directory. |
| Legacy Camp round trip in rendered PIE | Passed 88 checks across three round trips. `Saved/WeaponExpeditions/E2/PIE_Rendered_RoundTrip.log`. |
| Legacy weapon profile across a restart | `FullWrite` passed with victory and `FullRead` passed with defeat. Ran the existing maps in two rendered standalone processes with the legacy flag and the same isolated weapon profile. `Standalone_FullWrite.log` and `Standalone_FullRead.log`. |
| Independent source review | Addressed same-frame travel recovery, entry-room activation order, and obstacle checks for interaction. |
| Both authored weapon-search routes and packaged acceptance | Pending E3. |

## E3 — Table cards and game assets

**Files** — Update `Camp/GirlSaviorCampPlayerController.*` and `Camp/GirlSaviorCampWidgets.*`, `WBP_CampPreparation`, `DA_CampPrototype` and `Config/DefaultGame.ini`. Create the widget, DA, texture and map assets listed in the specification.

- [x] Build the card view, wire actions to the controller and restore focus through the existing modal. Verify the available and completed states and the two-of-three support gate in the normal flow.
- [x] Author both maps and their Data Assets from the [blockout recipe](RouteAndReward.md#blockout-recipe). Assemble the ordered list, assign it to Camp, save all packages, then reopen in a fresh Editor session. Verify exact saved asset references and three room IDs per route. Run Data Validation for the DAs and Map Check on both maps. Confirm a deliberate broken binding reports the room to repair and the real maps validate with zero errors.
- [x] Run `Automation RunTests GirlSavior.` and play both routes in PIE and Win64 Development from the table to both final exits. Confirm ownership after a restart and record the results in the work reports and linked open items.
- [x] Record the user's manual acceptance of the E3 gameplay mechanics.
- [ ] Record individual results for the remaining targeted [acceptance checks](#acceptance-matrix), including mouse and keyboard focus, narrow layout, empty and unavailable cards, a failed launch returning control to the table, and defeat from the entry Shooter after backtracking with the rifle.

### E3 execution record · 2026-11-28

The Camp table now reads `DA_ExpeditionCatalog`. The two cards use `WBP_ExpeditionCard` and distinct location textures. Both destinations use the shared combat stack. Each map has three authored rooms, an optional fight in the entry room, three required enemies in the second room, and a separate room with the reward and final exit. The early exit remains on the route behind the entry room.

| Check | Result |
| --- | --- |
| Saved assets | A fresh process loaded both definitions, their distinct icons, the ordered catalog and the assigned card Blueprint. Both maps passed Map Check with zero errors and zero warnings. Baked navigation connected the route on each map with the gate open. `Saved/WeaponExpeditions/E3/VerifyExpeditionCards.log`, `Worlds/FixPointVisuals.log` and `Worlds/BakeVerify.log`. |
| Data Validation | Both expedition definitions, the catalog and the Camp definition passed with zero errors and zero warnings. `Saved/WeaponExpeditions/E3/Validate_*.log`. |
| Native test suite | `GirlSavior.` passed 31/31, including the saved catalog and existing Camp, session, route and profile checks. `Saved/WeaponExpeditions/E3/AutomationFinal.log`. |
| PIE final exits | The rendered viewport probe passed 37 checks across both routes and two Camp returns. It cleared room 2 using player shots, picked up and extracted each reward with E, and confirmed that the saved slots changed only when the player confirmed the weapon editor. It equipped the recovered shotgun with `2` and shot the guardroom enemies. `Saved/WeaponExpeditions/E3/PIE_Injected_Write.log`. |
| Win64 Development | Build, cook, stage, Pak, IoStore and archive succeeded. Both new maps are in the cook list. The final archive adds the runtime Development probe and reuses the same cooked assets. `Saved/WeaponExpeditions/E3/Packaging.log` and `PackagingFinal.log`. |
| Packaged final exits and restart | `Write` passed 37 checks and returned twice. A fresh process on the same isolated profile passed the three `Read` checks, including ownership of both rewards and the saved `Pistol / Shotgun / empty` slot order. `Saved/WeaponExpeditions/E3/Package_Injected_Write.log` and `Package_Injected_Read.log`. |
| Packaged early exit and loss | `Edges` passed 39 checks and returned three times. An empty early exit left the shotgun search available. The probe applied lethal test damage after rifle pickup, verified the loss and then extracted the rifle through the early point in a new run. `Saved/WeaponExpeditions/E3/Package_Injected_Edges.log`. |
| Direct entry into either new map | PIE confirmed that both maps disable gameplay input and movement if Camp did not launch them. `Saved/WeaponExpeditions/E3/PIE_DirectMaps.log`. |

On 2026-11-28 the user manually tested E3 and reported that all mechanics worked correctly. The rendered probes used viewport input injection and UMG button activation. The user's report confirms the gameplay flow and gives no individual results for the targeted checks listed above.

## Verification commands

Use the locally configured UE 5.9 binaries and absolute project path from the workspace. Save logs and the package below `GirlSavior/Saved/WeaponExpeditions/`. Run Data Validation on the feature assets and compare any whole-project issues against the pre-change baseline.

```text
Build.bat GirlSaviorEditor Win64 Development -Project="<absolute-path-to-GirlSavior.uproject>" -WaitMutex
UnrealEditor-Cmd.exe "<absolute-path-to-GirlSavior.uproject>" -run=DataValidation -unattended -NullRHI
Automation RunTests GirlSavior.
RunUAT.bat BuildCookRun -project="<absolute-path-to-GirlSavior.uproject>" -target=GirlSavior -platform=Win64 -clientconfig=Development -build -cook -stage -pak -iostore -package -archive -archivedirectory="<absolute-path-to-Saved/WeaponExpeditions/Win64Development>" -map=/Game/Maps/Demo+/Game/Maps/TestMaps/CombatPrototype+/Game/Maps/TestMaps/CombatPrototypeRoute+/Game/Maps/TestMaps/CampPrototype+/Game/Maps/TestMaps/SupplyVault+/Game/Maps/TestMaps/AbandonedGuardroom -skipdeploy -unattended -nop4 -utf8output
```

The automation line runs in the Editor console. Inspect individual test outcomes and await suite completion. For the packaged smoke test launch the Development executable with `/Game/Maps/TestMaps/CampPrototype`. Use a clean isolated profile, without the all-weapons flag or cheat. A development probe may use an explicit empty test namespace. If the existing namespace requires all-weapons provisioning, extend the development-only storage selection independently of provisioning and assert it cannot write the normal profile. Use the same test namespace after restart to confirm persistence. See the current [Camp](../CampPrototype/Acceptance.md) and [weapon](../Weapons/ImplementationPlan.md#acceptance-matrix) suites for regression entry points.

`GirlSavior.TestWeaponExpeditions Write` exercises both final exits. `Read` reopens the table with the same `-GirlSaviorWeaponTestProfile=<32 hex digits>`. `Edges` starts with a separate clean profile and exercises an empty early exit, loss on defeat and a successful early extraction. Use `-ExecCmds` to run the command in the Development executable. The optional `-GirlSaviorExpeditionTestBackgroundInput` permits the active probe to dispatch input through a focused Slate viewport on a desktop without an active native window. Manual mouse and keyboard acceptance still uses the default input policy.

## Acceptance matrix

| Check | Expected result |
| --- | --- |
| Open the table on a clean profile | Two distinct icon cards with correct names, summaries, enemy roles and expected weapons. Weapon editor shows pistol in slot 1 and slots 2–3 empty. E, Escape, focus and preparation behave as specified. |
| Select the supply mission, then back out and select the guardroom | Selection changes independently of support and weapon drafts. Successful launch reaches the selected world. Verify each mission has exactly three authored rooms and a matching route ID. |
| Walk into either early point and continue | A prompt appears. Extraction happens on E. An empty early exit leaves the card and reward available. The early point remains reachable after picking up the weapon. |
| Fight in either room 2 and try the final exit early | The door blocks movement and attacks until the required three enemies are confirmed dead. The final point cannot extract before pickup. |
| Pick up the shotgun, extract through the final point and return | The weapon is pending before extraction. Completion opens only `Shotgun`, marks only the supply card as completed and leaves slots in their saved positions. |
| Find the rifle, die before extraction, then repeat through the early point | Bypass the room 1 Shooter on the first pass, then backtrack to it and die with the rifle. The result reports the rifle lost and it still spawns next run. The second run opens only the rifle reward and marks that card completed. Verify the rifle final exit as well in a fresh profile. |
| Start another run with the earned weapon | Manually place it in a slot and confirm in Camp. In a new isolated run or before finishing the other search, switch with the matching key and fire. The old loadout stays the same until explicit slot confirmation. |
| Save failure, return failure and restart | Before a successful write, the bag is retryable and the profile is unchanged. After a successful write, a failed trip to Camp can be retried and a full restart retains the weapon and prior slot order without duplicate ownership. |
| Legacy and direct-start behavior | Demo and old fixture maps play as before. The legacy route still supports its existing direct Retry and recovery tests. New maps opened directly show the table-start diagnostic and cannot grant an item. |
| Win64 Development package | Both card textures, worlds, doors, enemies and point references load. Launch and extract both missions through the table with a clean profile. Restart the process and confirm both weapons are owned exactly once. |

The short maps provide stage evidence for [weapon acquisition](../../OpenItems/GS-017-WeaponPlaytest.md), [table interaction](../../OpenItems/GS-019-CampInteractionPlaytest.md), [extraction](../../OpenItems/GS-015-ExpeditionReturnPlaytest.md) and [profile persistence](../../OpenItems/GS-022-SaveProgressPlaytest.md). Final rescue placement, production pacing and full checkpoint restoration have separate closure conditions.
