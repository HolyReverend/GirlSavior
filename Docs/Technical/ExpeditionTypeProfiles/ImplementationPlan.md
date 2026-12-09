# Expedition type profiles implementation plan

**Goal** — Put the existing selection and encounter balance for all five expedition types in editable Unreal Data Assets. A new departure takes the selected type's current settings. Continue takes the run's recorded settings.

**Architecture** — The Camp expedition catalog owns five shared type references. The trusted launch resolves the profile once and copies its values. The selector and encounter use those values. Checkpoint and Development replay store the value copy alongside their existing route and encounter records.

**Engine** — UE 5.9 Preview, native GirlSavior module and ordinary Unreal Data Assets.

[Roadmap step 26](../Roadmap/PlayableBaseline.md#step-26) · [Room selection design](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md) · [Encounter tuning design](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomTuning.md) · [GS-036](../../OpenItems/GS-036-ExpeditionRoomSelection.md) · [GS-022](../../OpenItems/GS-022-SaveProgressPlaytest.md)

## Scope and dependencies

- Use the existing catalog, mission definitions, wave assets, planner, checkpoint transaction and recovery. Both regions' Gathering cards use Gathering. Both weapon cards and their resource replays use Weapon Search. Step 26 keeps the current authored map and generation policy for every card, including Development Liora opt-in and its verified fallback.
- Preserve the exact current baseline values, rounding and seed draw order. A profile edits type-wide policy. A stage or map still owns its wave recipes, prerequisite lessons, authored encounter timings, mandatory objectives, compatible modules, destination and eligibility. Refining art, encounter pacing and the rollout to other generators belong to later steps.
- The active catalog assets and UE 5.9 Preview build are mandatory for the saved-asset check. Require an Editor or Development player session for the rendered checks. Keep profile edits and campaign data isolated in those verification runs.

## Delivery order

- [x] **26A — Profile contract and selection.** Implement the asset and pure settings calculations. Compare the five baked baselines against the current numerical behavior and seeded rescue records before dependencies ship. [Selection and profile fields](SelectionAndData.md)
- [x] **26B — Encounter policy and trusted launch.** Bind the selected type, apply its immutable wave policy, preserve authored recipes and verify new departures. Read the five assets back from the saved Camp catalog. [Encounter and authoring instructions](LaunchAndEncounters.md)
- [x] **26C — Checkpoint and replay.** Serialize the frozen type settings alongside the existing record. Prove older records still read and show an edited profile taking effect on a fresh departure while a saved departure keeps the former settings. [Checkpoint and replay contract](CheckpointAndVerification.md)
- [x] **26D — Integrated acceptance.** Build and run the focused and full Automation suites. Exercise the normal Table, fixed routes, pinned Liora generation and Continue in PIE and Win64 Development using isolated profiles. Record the player verdict and apply the [cleanup rule](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance). [Acceptance matrix](CheckpointAndVerification.md#acceptance-matrix) · [Player verdict and cleanup](Execution.md#player-verdict)

## Review focus

- Missing or duplicate type references fail new-departure admission before dispatch. A previously saved run can still use its recorded profile.
- A cross-type profile, invalid number, range that does not fit Liora's mandatory rooms, or incompatible mandatory wave is rejected with a diagnostic.
- Compare the current defaults with mathematical progression boundaries, including equal scores from different purchases, exact rounding ties, and the same seed across both Liora catalogs.
- Restore fixed, generated and fallback records with the same room and gate identities. Keep authored source validation and pending reservation identity. Compare old and newly written checkpoint versions.
- Verify that placed-only maps keep their original enemies and objectives when the type wave policy is present.

## Required skills

- `stage-orchestrator` and `writing-plans` for sequencing, status and acceptance.
- `ue-data-assets-tables`, `ue-cpp-foundations` and `girlsavior-expedition-content-validation` for schema, validation, authoring and saved references.
- `ue-serialization-savegames` for versioned checkpoint reads and retries.
- `ue-run-tests`, `ue-pie-python`, `ue5-performance-packaging` and `verification-before-completion` for integrated evidence.
