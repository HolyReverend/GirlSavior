# Step 54A test inventory

[Step 54](../Step54.md#54a--baseline-and-reversible-proof) · [Disposition rules](../ResetAndTests.md#step-54) · [Automation declarations](Automation.md) · [External and manual cases](Harnesses.md) · [Runner entry paths](RunnerPaths.md)

The source inventory covers all GirlSavior module C++ registrations, including declarations outside the module-root test folder. Third-party plugin tests do not form part of the GirlSavior ledger. The first owner is the planned first replacement step. Every replacement stays open until it has executed through the named successor. Findings here confer no authority to retire tests.

| Source baseline | Count |
| --- | ---: |
| Test directory C++ files | 128 |
| Registered declarations under Tests | 269 |
| Inline combat registration in the runtime source tree | 1 |
| Total declarations | 270 |
| Simple declarations | 269 |
| Complex declarations | 1 |
| Expected executable leaves after parameter expansion | 278 |
| EditorContext with EngineFilter | 263 declarations |
| EditorContext with ProductFilter | 7 declarations |
| Planned keep / adapt / archive | 115 / 155 / 0 declarations |
| Planned keep / adapt / archive after expansion | 115 / 163 / 0 leaves |

The V8 Game target excludes the module-root `Tests` folder. Every GirlSavior Automation declaration uses `EditorContext`, including the inline Pursuer declaration. External runtime probes have their own guards and profile requirements. A Development probe also needs its referenced packages in the cook. See [fixture lessons](../../Lessons/FixturesAndEvidence.md) and [the runner paths](RunnerPaths.md).

## Generated leaves

Each suffix below is appended to `GirlSavior.ExpeditionRuntimeGeneration.TableReturnRooms.`. All nine adapt at step 56 to physical admission with the same mission and mode. Retain the room topology and spur observations in the [complex case](../../../../GirlSavior/Source/GirlSavior/Tests/RuntimeExpeditionTableLaunchTests.cpp#L442).

| Beautified suffix | Source parameter |
| --- | --- |
| Rescue.Liora | Rescue.Liora |
| Reconnaissance.Borderland | Reconnaissance.Borderland |
| ResourceGathering.Weapon | ResourceGathering.Weapon |
| ResourceGathering.Borderland | ResourceGathering.Borderland |
| Hunt.Stonebreaker | Hunt.Stonebreaker |
| WeaponSearch.Shotgun.Search | WeaponSearch.Shotgun Search |
| WeaponSearch.AssaultRifle.Search | WeaponSearch.AssaultRifle Search |
| WeaponSearch.Shotgun.Replay | WeaponSearch.Shotgun Replay |
| WeaponSearch.AssaultRifle.Replay | WeaponSearch.AssaultRifle Replay |

The runner evidence comprises 53 native source files with entry settings and 380 script paths, including historical forks and per-run copies. These are path counts and do not enter the Automation totals.

## Reconciliation

[Step 55](../Execution55.md) adds 12 leaves. Run `CompareAutomation.py <index.json> --visits` for the expected 292. The seven [campaign cases](../../../../GirlSavior/Source/GirlSavior/Tests/VisitTransactionTests.cpp), three [route cases](../../../../GirlSavior/Source/GirlSavior/Tests/VisitRouteTests.cpp), [archive](../../../../GirlSavior/Source/GirlSavior/Tests/VisitArchiveTests.cpp) and [capacity](../../../../GirlSavior/Source/GirlSavior/Tests/VisitCapacityTests.cpp) supplement all 280 original cases. [Independent Win64 writer and readers](../../../../GirlSavior/Tests/VerifyCampaignVisits.py) use disposable profiles.

The [54B suite](../../../../GirlSavior/Saved/Step54Evidence/Suite54B5/index.json) adds `GirlSavior.Save.Campaign.EpochIsolation` to the 54A total. Run `CompareAutomation.py <index.json> --epoch`. All 278 baseline names plus the two additions executed once. The historical leaf `GirlSavior.Save.Campaign.LegacyImport` now requires rejection and a clean New Game. MalformedLegacyHeader tests the decoder in isolation and checks that no recovery is offered. NewestContentError uses a new campaign reward. Weapons.Profile.Recovery verifies the retired namespace, valid surviving selection, damaged peer and future epoch on the current disk format. [Factories and former probes](Factories.md)

The [54A passage test](../../../../GirlSavior/Source/GirlSavior/Tests/SeamlessPassageProof.cpp) adds one leaf. Run `CompareAutomation.py <index.json> --passage` for that revision. [Suite A](../../../../GirlSavior/Saved/Step54Evidence/SuiteA/index.json) contains 279 completed successes, including 20 with warnings. No original name was lost, retired or merged. The separate [rendered runner](../../../../GirlSavior/Tests/RunSeamlessPassage.ps1) drives the same handoff in PIE and Development. [Trace checker](../../../../GirlSavior/Tests/CheckSeamlessPassage.py)

The source disposition equation is 278 leaves = 115 kept + 163 adapted + 0 archived. The successor total is pending future discovery and verification. Count each realized retained or replacement leaf once. Record additional synthetic faults and physical-crossing leaves separately, along with split and merged cases.

The accepted Gallery TheatreTest4 Editor report reconciles exactly with the current source ledger. All 278 names match and have Success state. Source-only names, runtime-only names and duplicate paths are all zero. The earlier Suite6 report contains 275 leaves and predates Curtain, CurtainClock and Finale. These historical reports are provenance for the accepted baseline. Fresh 54A Editor discovery logged 278 names, matching all 278 source leaves one for one, with zero missing, extra or duplicate names. The fresh report records all 278 tests as Success, and the log confirms the queue completed 278 tests. [54A discovery and completion log](../../../../GirlSavior/Saved/Step54Evidence/Baseline/Tests.log) · [54A report](../../../../GirlSavior/Saved/Step54Evidence/Baseline/index.json) External runners and manual presets were catalogued separately and were not invoked for this inventory. [TheatreTest4 report](../../../../GirlSavior/Saved/Gallery54/TheatreTest4/index.json) · [Suite6 report](../../../../GirlSavior/Saved/Gallery54/Suite6/index.json) · [Comparison script](CompareAutomation.py)
