# Save reset and test disposition

[Plan](ImplementationPlan.md) · [Storage owner](../../../GirlSavior/Source/GirlSavior/Save/GirlSaviorCampaignSaveSubsystem.cpp) · [Slot storage](../../../GirlSavior/Source/GirlSavior/Save/GirlSaviorCampaignSlotStorage.cpp)

## Step 54

Before code removal record each discovered Automation name, test file, external PIE or packaged runner, fixture and affected assertion. Match the discovered suite against source declarations and list excluded build configurations. The 2026-12-15 source scan, repeated on 2026-12-16, covers 128 .cpp files in `Source/GirlSavior/Tests` and 269 line-leading IMPLEMENT_*AUTOMATION_TEST declarations. These counts describe source candidates. Runtime parameterizations, macros outside the pattern and scripted probes require independent discovery.

| Source filter, case sensitive | Files | Declarations in those files |
| --- | ---: | ---: |
| ExpeditionTable, RequestLaunch(, RequestResume(, OpenLevel, TravelFailure | 19 | 89 |
| ActiveExpeditionCheckpoint, CampaignBank, EarlyExtraction, EarlyReturn, EarlyExit, PendingExpeditionResult | 28 | 119 |
| Union, counted once | 33 | 123 |

Use the same search plus call-site tracing, menu labels, map names, redirects, old two-button resume probes, save loaders, fixture launchers and teardown checks. Review every case in a matching file individually. For each old test record keep, adapt or archive, reason, successor, owner step and result. Reconcile the old total as kept + adapted + archived. Reconcile the new total as distinct retained leaves + distinct replacement leaves + additions. Map split and merged leaves explicitly and count each new leaf once. Record generated subcases separately. No reduction target.

| Group | Disposition and successor |
| --- | --- |
| RuntimeExpeditionPlannerTests, route size, room joins, side puzzles, encounter and loot tests | Keep deterministic and content assertions. Adapt setup where travel or absolute transforms are assumed. Add local-to-world rotation and stable IDs in steps 55–57. |
| CampPreparationTests, CampExpeditionSessionTests, CampPIEAcceptance, RuntimeExpeditionTableLaunchTests | Keep access and loadout validation. Replace Table launch with physical crossings, wrong-way and duplicate events, cancellation, lock reasons, all nine mode combinations and no launch on save in steps 56–60. |
| CampTravelRecoveryPIE, checkpoint arrival, completion, settlement, results and menu probes | Preserve generic engine-travel coverage where still used. Port expedition failures to missing module, delayed stream, blocked seam and lost transaction. Test main-menu active restore and door re-entry independently in steps 58–60. |
| CampaignSaveTests, CampConstructionV11CompatibilityTests, old import witnesses, historic bank and shell fixtures | Preserve corruption, write order, history, unlock and settings assertions on fresh data. Replace compatibility expectations with one-time reset and explicit old-format rejection. Retire only old-format-only cases after replacement proof. |

Archive obsolete test sources and reproducible fixture descriptions under `Archive/Expeditions/PreSeamless/Tests/` outside build discovery. Exclude live player saves, old playable profiles and local cache data. Record original paths and coverage successors. Remove old dependencies, automatic registrations and launch shortcuts in the same pass. Re-run discovery and prove the replacement actually executed. Steps 60 and 62 close the ledger.

## One-time reset

**[Executed on 16 December 2026](Execution.md#54b-storage).** The project cutover is complete. Retain the first-boot barrier for unopened installations. Keep E1 data, user preferences, content, source, work products and non-save evidence. No legacy import or migration.

1. Enumerate the actual save roots and profile prefixes used by Editor, PIE instances, standalone, packaged Development and installed builds, including custom launch profiles. Close or acquire exclusive leases on writers. Record a manifest of exact project-owned paths, slot types, counts and format. Resolve canonical roots, reject traversal, links outside the root and unrecognized owners. Do not remove the whole Saved tree.
2. Use the existing storage owner and validated slots for Campaign, CampaignPIE, CampaignPIEPlaytest, CampaignPlaytest, CampaignTest variants and legacy WeaponProfile, WeaponPlaytest and WeaponProfileTest variants. Include both _A and _B, validated _H_ history pages, pending recovery files, imported profiles and gameplay saves in test launch directories. Inspect real suffixes and overrides before deletion. Retire old replay seeds that auto-copy saves back. Isolate synthetic test inputs from playable roots.
3. Before any bank read, fallback or legacy import, record a durable reset-in-progress marker per root outside the retired namespaces. Close writes, remove old campaign, checkpoint, result, VN progress, history and unlock data through storage reset operations. Verify absence by re-enumeration. Mark the new epoch complete and only then allow new saves. Enforce a separate namespace and format discriminator for the new epoch. Missing marker with valid new data must preserve those saves. A verified empty or absent old root starts clean. An unreadable or unwritable store reports an explicit failure and cannot cause an endlessly repeating wipe.
4. For installed copies run the same one-time barrier at first start of the new build. If interrupted, retry only still-pending old entries, refuse legacy fallback and keep new progress safe. A later old save copied back stays ineligible. A locked root or partial deletion blocks completion for that root and records the exact failure.
5. Exercise empty, A-only, B-only, both banks, damaged newer bank, orphaned history, legacy-only, mixed old/new and interrupted reset. Verify no Continue on clean boot, new game survives two restarts, preferences survive, old import stays disabled, report and VN progress start empty, and unrelated sentinel files remain intact. Record actual deleted counts and unresolved roots. Build fresh test campaigns through supported factories for all later checks.

## Required skills

Use `ue-serialization-savegames` for reset and verification, `save-systems` for crash recovery and `ue-run-tests` for discovery, execution and archive reconciliation.
