# GirlSavior codebase audit and refactoring

Started December 6, 2026. Baseline `9b21561b2442b869ea3f67b924806da660ffc688`, Unreal Engine 5.9 Preview CL 60738873. The tracked tree was clean. Untracked AgentInstructions and Blender work were already present. The audit follows the user's twenty-section brief and the accepted Step 18 gameplay baseline. [Architecture](Architecture.md) · [Roadmap](DevelopmentRoadmap.md)

Preserve game rules, balance, UI flow, saved Blueprint and Data Asset wiring, deterministic expedition generation, save versions, migrations and retry behavior. The user authorized in-project refactoring and verification. Scope includes all first-party native runtime, diagnostic and test code. Ancillary authoring and documentation code is inventoried separately. PinWright is a vendored disabled plugin. Build inputs, logs and measurements are retained in `GirlSavior/Saved/CodebaseAudit20261206/`.

## Work and acceptance

| Work | Owner | Evidence required | Status |
| --- | --- | --- | --- |
| Baseline and final static measures | Primary | Same source filters and counting method, module edges, include graph, hotspots and clone candidates | Baseline captured |
| Baseline Editor and saved-content Automation | Primary | Build exit, fresh report, warnings and fixture verification | 201 passed, including 14 with warnings. Rendered Gathering baseline passed |
| Expedition layout and replay | Bounded worker, primary integration | Same seeded lengths, random stream and record/fallback decisions, focused and full Automation | Editor Automation passed |
| Weapon checkpoint projection and publication | Bounded worker, primary integration | Rejected restored burst leaves the prior weapon set, schedule and notifications intact. Valid restore publishes the saved tune and deadline. Same asset and save contract | Reproduced before the fix, passed after it |
| Remaining native systems and dependencies | Primary with bounded audit results | Review Camp/Save/UI, gameplay components, active tick sites, build inputs, ownership and dead symbols. Apply justified changes with focused checks | Editor build, full Automation and project Blueprint compilation passed |
| Independent audit and gameplay verification | Independent reviewer and Unreal QA after integration | Actionable findings resolved. Verify Table launch, return and repeat using isolated saves. Compare measured traces and build/test evidence | Source findings resolved. Rendered Gathering and generated Continue passed. Packaged Gathering passed |
| Comparable compilation timing | Primary | Identical Editor target, toolchain and one-file change in two fresh source copies | Measured. The one-file requests still schedule 219 actions |

## Required skills

- `stage-orchestrator` and `writing-plans` for staged scope and acceptance evidence.
- `systematic-debugging` and `test-driven-development` for reproducible failures and regression checks.
- `ue-run-tests` and `verification-before-completion` for fresh build and Automation evidence.

## Source measurement method

`measure.py` counts source files and physical lines. A lexical pass excludes blank and comment-only lines from code lines. Production, diagnostic file suffixes and the module-root `Tests` directory are counted separately. Native type and function counts identify definitions matched by source patterns, with templates, macro-generated declarations and unusual signatures incompletely covered. Function complexity is a lexical branch count for triage. It can include conditions inside lambdas and does not represent a compiler control-flow graph. Counts of tick declarations and opt-ins describe source configuration. Actual active instances require runtime evidence.

## Inventory and risk review

The file and symbol inventories are in `Baseline/StaticDetailed.json`. The 13 native source groups share one Runtime module. All 13 groups are reachable from one another in the directory-level include graph. The 737 resolved native file edges had zero file-level cycles. The directory result measures feature coupling. It does not imply a C++ include or module build cycle.

| Source area | Responsibility and evidence used to judge changes |
| --- | --- |
| Camera and Characters | Pawn movement, dash, aim and camera framing have different update order contracts. The camera rebuilds floor geometry after visible room and world changes. Its repeated region membership queries need a focused measurement and matching streamed-room and occlusion checks before introducing a cache. |
| Core and Combat | The controller collects ordered input edges. Aim completes before fire consumes them. Fire schedule preserves a ready tap after release and an already-paid cooldown across cancellation. Safe-area registration uses a real capsule-contact check in addition to overlaps. Projectile blocker priority, attack ownership and delayed cleanup need the live objects and their original update order. |
| Enemies and Encounters | Threat arbitration, deferred retirement, held checkpoint restore and wave deadlines share the encounter as the run owner. Normal AI path refresh is throttled. Campfire egress runs before its throttle so protected players receive immediate retreat behavior. Disabling whole ticks would change these contracts. |
| Expeditions | The largest group covers the session and travel, deterministic assembly, authored mission binding, checkpoint adapters, loot, objectives, puzzles, hearth and upgrades. Planner/replay had two copies of the seeded requested-length rule. A persisted layout still requires format, destination, live content and fallback checks at their respective boundaries. Musical Plates, rescue portal and loot cache already enable ticks only for their active interaction or presentation phases. |
| Support and Feedback | Support uses weak transient targets, owns timed effects and clears bindings during shutdown. Ready activations can poll while targets are behind geometry or outside the view. A lower polling frequency would postpone some legitimate activations. Feedback retains camera-dependent and time-dependent work on its active update path. |
| Progression and Weapons | Progression resolves immutable purchases and XP rules for a run. Weapon rows carry Blueprint class, projectile and presentation references. The reflected three slots allow saved gaps. Whole-loadout equality is now a native value operation. Runtime weapon checkpoint staging must preserve exact ammo-independent cooldown and rifle random state. |
| Save | Bank, codec and history have distinct fault and compatibility responsibilities. The checksum, exact retry bytes, legacy hash, lease and recovery guards support active cases. Canonical full-intent comparison now lives with the encoder. |
| Camp | The controller owns page, drafts, acknowledgement and input focus. The same three action handlers were previously cleared at four widget replacement/teardown sites. The short facing-sensitive interaction prompt poll is paired with live target resolution when the player presses Interact. |
| Build and authoring | Game and Editor both use the same project module. Runtime references cover geometry, AI and navigation, input, UI, asset registry, physics, Niagara and JSON. No engine dependency was removed based on transitive inclusion. The vendored disabled PinWright plugin and engine source stay outside the refactor. The file inventory also lists the authoring, verification and documentation scripts separately. |

The lexical clone scan flagged two clusters. The repeated weapon checkpoint tuning projection represents the same rule. The loot component and initialization record have similar field lists with different ownership and lifetime. Merging them would mix authored input, accepted values and live references. The scan was supplemented by checks of native call sites, reflected declarations and asset strings. The native expedition outcome's exit-kind field was written and never read. Save and settlement keep their own authoritative ending. The four apparently unused displayed-text HUD methods are Blueprint-visible. The presenter property `PistolShot` appears in the saved Blueprint package and remains a compatibility property. Native references alone are insufficient evidence to delete these members.

The source search found no separate operating-system minimize, suspend or activation handlers in the runtime module. Viewport key flushing, input cancellation and deferred focus serve the authored Camp and combat flow. World teardown, retry, paused dispatch, failed travel and weak-reference guards continue to protect observed failure modes.

`Candidate/LifetimeInventory.txt` records the native pointer, scheduling and readback sites used in the audit. Owner-bound weak lambda callbacks are used in support expiry and travel recovery. The explicit `LoadSynchronous` sites found by the scan are in catalog admission, asset validation, generated layout preparation and launch/replay. Those operations can still affect transition time. The Gathering comparison excludes transitions, and provides no measurement of the generated map materialization load.

## Baseline execution

- Non-unity Editor Development completed 219 actions in 136.27 s. Repeating the invocation compiled 219 actions in 132.70 s. This repeat is a second rebuild observation. It is not a valid incremental measurement. The installed UBT needed access to an accelerator root to start. An earlier attempt reported repeated access denial from the default ProgramData location. The existing [local UBT recovery guidance](Lessons/CodeAndSavedAssets.md#moving-c-ownership-while-preserving-saved-assets) applies.
- Editor Automation ran `GirlSavior.`. All 201 tests succeeded, including 14 with warnings, with exit 0 and zero failed, skipped or unfinished cases. Evidence `BaselineAutomation/Report/index.json` and `BaselineAutomation/Tests.log`.
- The rendered baseline runs the saved Camp Table, early Gathering exit at 1/2, a distinct repeat run, the quiet branch, final claim and exit at 2/2, and both reports. It writes isolated campaign banks and captures the gameplay trace and process memory. Evidence `BaselineGathering/Result.json`, `Launch.json`, `Gameplay.utrace`, `Timing.csv` and `ProcessMemory.csv`.

## Changes and why they are bounded

- One planner function resolves seeded requested length for planning, preflight and replay. Recorded generated layouts share validation and puzzle preparation, with caller-specific identity, fixed-witness and authored fallback checks preserved.
- One route method finalizes the outcome used by the local HUD. It replaces separate exit and defeat implementations and drops a write-only native exit-kind field. The encounter still arbitrates and settles the authoritative ending before publishing the local outcome.
- The save codec keeps its two byte encoders private. The save subsystem uses the same canonical comparison for committed and pending full intents, and the archive digest retains the historical encoding. The defaulted weapon loadout equality replaces the manual field comparisons in persistence and the Development replay witness.
- A pause widget owns its action unbinding. Camp recovery, result replacement, return from pause and teardown use that action before dropping the widget. The combat HUD also uses it on checkpoint pause dismissal and before replacing a detached instance. Focus, input and pause ownership still use their existing paths.
- Removed unused C# imports and dormant template module examples. There were no removed or merged reflected classes, components, subsystems or modules. No engine modules or settings changed. No game-specific protection or lifecycle guards were removed. The saved Blueprint and Data Asset names, fields and files were preserved.

## Checkpoint restore regression

Before the fix, rifle burst validation could reject a checkpoint after the old weapon objects had been replaced and `OnWeaponChanged` had fired. Successful restoration also broadcast before giving listeners the restored cooldown. The regression test rejects a burst that exceeds the equipped rifle's limit while requesting a different slot, damage and cooldown. It then restores a valid burst and checks the published slot, output damage, deadline and random stream. The pre-fix report failed its four original assertions as expected. The process exited 0, so the failing report entry is the evidence. See `CheckpointRedAutomation02/Report/index.json`.

Launch preflight and live restore now apply one native tuning projection from the checkpoint record. Live restore checks rifle bounds before constructing replacement weapons. It restores burst state on the prepared weapons, then publishes the deadline, caller's slot snapshot and active equipment before `OnWeaponChanged`. Independent review caught the caller's slot snapshot initially following the notification. The corrected order is now covered inside the event handler in the regression test.

## Source comparison

| Metric | Baseline | Candidate |
| --- | ---: | ---: |
| Native gameplay C++ physical lines | 58,786 | 58,821 |
| Native gameplay C++ code lines without comments or blanks | 52,683 | 52,711 |
| Development diagnostics C++ physical / code lines | 15,681 / 15,082 | 15,680 / 15,081 |
| Module-root tests and fixtures C++ physical / code lines | 28,811 / 27,025 | 28,913 / 27,120 |
| All scoped C++ physical / code lines | 103,278 / 94,790 | 103,414 / 94,912 |
| Native C++ files including headers, gameplay / diagnostics / tests | 235 / 15 / 86 | 235 / 15 / 86 |
| Recognized gameplay class / struct definitions | 120 / 208 | 120 / 208 |
| Recognized gameplay interfaces / components / subsystems | 1 / 7 / 3 | 1 / 7 / 3 |
| Recognized gameplay function definitions | 2,085 | 2,090 |
| Gameplay frame-update definitions / tick-capable assignments / core ticker registrations | 17 / 11 / 3 | 17 / 11 / 3 |
| First-party modules / public module edges / private module edges | 1 / 7 / 8 | 1 / 7 / 8 |
| Resolved native file include edges / file cycles | 737 / 0 | 740 / 0 |
| Cross-group include directions / strongly connected groups | 74 / 1 | 74 / 1 |
| Exact cross-file clone windows passing the scan heuristic | 8 | 3 |

Runtime C++ grew by 35 physical lines (+0.060%) and 28 code lines (+0.053%). The total scoped C++ grew by 136 physical lines (+0.132%). The new regression accounts for 102 physical lines. Atomic staging adds more lines than the verified deduplication removes. Substantial net reduction remains open.

The three highest lexical complexity estimates stayed at 250 for `BindRoute`, 149 for `ValidateAssemblyGraph` and 124 for `RequestLaunch`. Each of these combines domain restrictions across authored content and live or replay admission. The result flags them for deeper decomposition around validated data boundaries. It does not show that they are safe to remove. The settlement handler fell from 157 to 147 body lines with its estimate holding at 42. File inventories and heuristics are retained in `Baseline/StaticDetailed.json` and `Candidate/Static.json`.

## Independent review

The reviewer traced authored and generated replay, fixed fallbacks, encounter outcomes, the native save codec and retry equality, Camp and checkpoint pause ownership, restore staging and synchronous listeners. The reviewer found two additional modal cleanup paths and the stale output problem during weapon publication. The corrected source was reviewed again. The scoped audit also checked camera, combat, AI, support, feedback, route and travel lifetimes and documented candidates whose proposed changes require fresh timing or parity evidence. A broader reduction in feature coupling remains open.

A separate architecture pass examined the three largest hotspots. Catalog admission checks the declared path and puzzle reservations. World binding checks the placed actors, doors, interaction bounds and enemies. Checkpoint binding adds directional entry markers and persistent source IDs, then signs the admitted live geometry. The room validator computes layout-relative grid coordinates. The checkpoint uses rounded world coordinates to derive its directional thresholds and signs the actual marker transforms. These checks cover separate failure cases. Step 17E demonstrated successful route setup followed by recovery when the saved Combat Clear checkpoint bindings were missing. JSON replay additionally creates a fresh `RunId` and checks its seed and full canonical record. Continue preserves the `RunId` and validates acknowledged sources and the bound signature. [Step 17E evidence](ExpeditionCheckpoints/Acceptance.md#17e-integrated-acceptance)

Two smaller duplicate room-rule checks remain identified. `BindRoute` validates room rules before `ValidateHunt` repeats them. The fixed Gathering resolver repeats the rule validation already performed at the start of `ValidateResourceGathering`. The scope is two repeated checks with an estimated one-line reduction. A future change in these files can cover `GirlSavior.EliteHunt.Route.Authored`, Gathering `.RouteGate`, `.SavedMap`, `.Definition` and `.Launch`, with the existing Gathering diagnostic precedence before actor validation preserved.

## Candidate Editor and authoring verification

| Check | Result | Evidence under `GirlSavior/Saved/CodebaseAudit20261206/` |
| --- | --- | --- |
| Editor Win64 Development, non-unity | Pass, 219 actions in 118.44 s. An earlier build exposed the missing direct include for the Camp pause widget. The corrected build includes it. | `FinalEditorBuild02/Status.txt`, `BuildConsole.log`, `Arguments.txt` |
| Full `GirlSavior.` Automation | Pass, 202 of 202, with 10 warning-bearing successes. Every baseline case ran again. The added checkpoint case passed with no warnings. No new warning-bearing tests appeared. | `FinalAutomation/Report/index.json`, `AutomationComparison.json` |
| Existing campaign compatibility fixtures | Genuine Editor v9, genuine v10 Gathering compatibility, earlier v10 checkpoint read, pinned settlement history and settlement retry passed. The run did not execute older game binaries against new campaign banks. | `FinalAutomation/Report/index.json` |
| Saved project Blueprints | 51 compiled with zero errors, warnings or failed loads. The UE commandlet requires a project-relative allowlist path. The earlier attempt with an absolute allowlist path failed this filter. | `FinalBlueprints02/Compile.log`, `Arguments.txt`, `ExitCode.txt` |
| Ancillary tooling | Parsed 61 tracked first-party Python files and syntax-checked both progression JavaScript files. The 96 level-design tooling tests passed with `PYTHONUTF8=1`, which is required for the fixtures containing characters outside the host default code page. | `AuthoringTests.log` |

## Controlled compilation comparison

Two fresh source-only project copies used the same UE 5.9 Preview installation, MSVC 14.50.35739, non-unity Editor Development target, eight compiler processes and the same accelerator settings. Each first compiled from an empty output directory. The incremental request appended the same single comment to `GirlSavior.cpp` in each copy. All four commands exited 0.

| Build request | Baseline | Candidate | Actions per revision |
| --- | ---: | ---: | ---: |
| Clean Editor build | 128.65 s | 121.71 s | 220 |
| Rebuild after the same one-file edit | 116.14 s | 115.34 s | 219 |

The one-file request still rebuilt the shared precompiled header and almost the whole native target in both copies. A subsequent dry action export with no further source changes still listed 219 actions. UnrealBuildTool reported that the existing `SharedPCH...h.dep.json` in the project target output did not belong to a mounted dependency-cache partition. It treats that failed lookup as an unavailable dependency list and schedules the shared header and dependent compilation actions. The measured times describe the installed toolchain's rebuild behavior. They do not establish true incremental time or a compilation speedup. Evidence `BM/Results.json`, `BM/NoSourceChange.ubt.log` and `BM/NoSourceChangeActions.json`.

## Rendered performance and process memory

The paired traces use the saved Camp Table and Resource Gathering maps, the default 1280 × 720 PIE viewport and the same quiet-branch witness. The host ran Windows 11 with a Ryzen 7 9700X, 32 GB RAM and a GeForce RTX 5080 using D3D12 and driver 616.92. Each process runs an early return and a complete return. The seven checked map and data asset hashes matched. Each leg started three enemy attacks and ended with full hero health in both captures. The witness used the existing movement and interaction probes and could invoke bound handlers for some widget selections. Samples exclude both two-second transition edges. `UWorld_Tick` is summed per frame on the Game Thread. The render scope is the deferred renderer CPU event. Frame scope is inclusive and may include frame pacing. Memory is the working set and private bytes of the entire Editor process.

| Metric | Early baseline | Early candidate | Full baseline | Full candidate |
| --- | ---: | ---: | ---: | ---: |
| Included engine frames | 1,194 | 1,187 | 9,673 | 9,670 |
| World update p95, ms per frame | 1.073 | 1.235 | 1.169 | 1.096 |
| Engine frame scope p95, ms | 9.113 | 9.255 | 9.199 | 9.091 |
| Deferred render CPU scope p95, ms | 2.896 | 3.469 | 3.305 | 3.129 |
| Median Editor working set, MiB | 3,810 | 3,844 | 3,812 | 3,841 |
| Median Editor private memory, MiB | 7,472 | 7,508 | 7,472 | 7,502 |

The two legs moved in different directions for timing. The early render scope was 0.57 ms higher. The working set was 29 to 35 MiB higher. One matched PIE run per build provides a diagnostic observation. It is insufficient to attribute the changes to the patch or clear the native-resolution, dense-combat, GPU or long-session acceptance criteria. The trace analyzer reported allocation-tag errors. The comparison uses the OS process measurements for memory. Evidence `FinalGathering02/BaselineComparison.json`, `Gameplay.utrace` and the matching `BaselineGathering` outputs. [Performance acceptance criteria](GraphicsPerformanceAcceptance.md)

The first candidate run completed extraction and recorded a unique award with counts 1 original, 1 credited and 0 lost. Its witness compared the short pickup label to the full settlement label as if they were identical and failed. The retry mapped the authored aliases exactly and verified both quantities and the total row count. The trace comparison uses the passing retry. Evidence `FinalGathering/Result.json` and `FinalGathering02/Result.json`.

The cold Continue witness started a fresh Editor process with a copy of the complete checkpoint banks from the passing retry. It held input, position and world time before release and verified the banks remained byte-identical while paused. After release it restored the same run ID, the 2/2 objective, the open gate and exact bag contents. Repeating the shared-cache interaction did not issue another award. The optional reward matched the earlier draw. The run returned to the saved Camp and opened its report. Evidence `FinalGatheringColdContinue/Result.json`, `Launch.json` and `ExitCode.txt`.

A separate generated Liora witness resumed the original run on an 11-room main path with 13 rooms total and entry `Supply.Entry` at `Start.SafePocket`. An unavailable catalog was rejected with both banks intact. Normal Continue held the world for 1.005 seconds, resumed at the saved entry with 100 health and exercised duplicate Continue. The command exited 0 with the native `GIRLSAVIOR_17D_PASS scenario=Generated` marker. The Python JSON from this mode contains partial presentation telemetry. Evidence `PauseRecovery/Harness/FinalGeneratedPauseRecovery/Editor.log` and the [QA record](../../GirlSavior/Saved/CodebaseAudit20261206/RuntimeVerification.md).

## Win64 Development verification

- The non-unity game build passed with 132 actions in 82.93 s. The cooked asset commandlet completed 789 packages with one warning. AutomationTool initially returned exit 1 during staging because its generated install marker was outside the workspace. The authorized archive pass used the completed isolated cook and returned exit 0. Evidence `FinalWin64Build/Status.txt`, `UATCookFinal/ConsoleRedirect.log` and `UATArchiveFinal/ExitCode.txt`.
- The package inventory independently confirms nine required saved map and data entries in the IoStore inputs and records seven executable and container hashes. The archived game matches the linked executable. Evidence `FinalPackageInventory.json`.
- `Seed`, `Complete`, `Extract` and `Report` ran in separate packaged processes with isolated banks and returned exit 0 with explicit pass markers. The repeat run ID stays the same through objective completion and extraction, the random award stays `WatchmanFiringPin`, and the reopened report acknowledges once and makes the mission card available. Evidence `FinalPackageWitness/`.

## Acceptance status and remaining checks

This pass establishes a native inventory, several tested simplifications, a confirmed checkpoint fix, and runnable scripted evidence for the affected saved content. The full brief remains open on a substantial net reduction and lower feature coupling. The source changes preserve reflected identities and the save format, with legacy-reader tests and packaged restart evidence for the checked cases. The riskier proposed removals need stronger gameplay or timing evidence before changing ownership, admission or scheduling. Agent token totals were unavailable, so no change in context cost was measured.

- Repeat the benchmark at the target preset and resolution. Include dense combat, a generated room layout and at least three Camp-to-expedition cycles, with world object, timer/subscription and GPU evidence after each return. Use a valid allocation trace for memory ownership. A true incremental comparison needs an action graph that reuses the shared precompiled header.
- Review authored focus and animation through ordinary mouse and keyboard play, including Camp result pause, settlement acknowledgement, weapon switching, and checkpoint pause or cancellation. The scripted witness can dispatch bound widget handlers.
- Keep manual defeat, dense combat restoration, and checkpoint continuation during a puzzle or rescue on the existing playtest cards. One complete Gathering witness and the saved-content suites establish a bounded verification scope. [Save playtest](../OpenItems/GS-022-SaveProgressPlaytest.md) · [Graphics performance playtest](../OpenItems/GS-043-GraphicsPerformanceBudget.md)
