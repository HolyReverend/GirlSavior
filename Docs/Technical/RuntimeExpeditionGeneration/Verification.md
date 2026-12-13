# Runtime generation verification and acceptance

**Current Table policy, 13 December 2026.** [Revision 4 and its evidence](Execution.md#table-generation-revision) supersede the compact rollout and fixture-only size restrictions in this stage plan. All generated cards use level-scaled maps and one to four detours that the player may skip on fresh departure. Saved layouts keep their original profile.

[Implementation plan](ImplementationPlan.md) · [GDD checks](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#критерии-проверки)

## Evidence and tools

Use a fresh UE 5.9 Release Editor build. Follow the [project build and Automation commands](../../../Codex/UnrealMCP.md) for the actual engine association and the project's documented editor-state workflow. Run the new `GirlSavior.ExpeditionRuntimeGeneration` filter, then `GirlSavior.ExpeditionRoomSelection`, `GirlSavior.ExpeditionCheckpoints`, `GirlSavior.ExpeditionRouteVariety` and existing campaign and mission suites. Run full `GirlSavior.` before rollout. Capture a fresh Automation export and log per invocation, include succeeded-with-warnings, and verify that the expected tests ran to completion. Use a rendered run for collision, path and readability proof.

For each packaged stage from the repository root use the documented `GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -Phase Full -OutputRoot GirlSavior/Saved/RuntimeExpeditionGeneration/<step>/<attempt>` with unique paths. Record the engine/build fingerprint, effective policy and cooked dependency inventory. Use isolated campaigns and save roots, one clean frozen input per witness, and independent copies for any scenario that completes a one-time mission. Keep code revision, content revision, level/max, mission/region/mode, seed, accepted size, per-path counts, roles, failed attempts, fallback reason, plan/state digest, bank generations and entry point in every witness. [Current package script](../../../GirlSavior/Build/PackageGirlSaviorWin64.ps1) · [Known Step 33 evidence](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRouteVariety/Verification.md)

<a id="native-and-catalog-gates"></a>

## Steps 38–39 · Native and catalog gates

| Proposed test family | Inputs and expected result |
| --- | --- |
| `GirlSavior.ExpeditionRuntimeGeneration.SizePolicy` | Assert all worked type weights and 10/10, 10/50 and 50/50 counts. Exercise equal normalized progress, a fixed-size card, a gap in compatible sizes and the maximum-only rule. Cover 20/21, 30/31, 40/41 and 36/37. Keep 51/52 as a campfire formula check in isolation. Runtime layouts above 50 reject. |
| `GirlSavior.ExpeditionRuntimeGeneration.PlanAndFit` | Linear Recon, compact fork/merge Liora and a mixed-size footprint witness. Same frozen request and reordered source descriptors resolve equivalent layout. Check duplicate/orphan endpoints and IDs, door height or direction mismatches, bad rotations, overlap, missing cap, unavailable rare module, bounded exhausted search and known-good generated reserve. Seed reuse here is reproduction evidence. |
| `GirlSavior.ExpeditionRuntimeGeneration.ProgressionGraph` | Inject a bypassed introduction, wrong target, unordered landmarks, bad cache or objective dependency, gate leak, dead-end-only required milestone, missing early retreat and a one-way invalid return. Keep at least one valid navigation-ready case for each intended phase. |
| `GirlSavior.ExpeditionRuntimeGeneration.ContentEligibility` | Assert puzzle guarantee and exact finite probability weights, no battle for a lone spur, 75/25 combat subtype, a three-family complementary case and an unavailable case. Check distinct puzzle and trap family IDs, blocking puzzle quota, global and per-path rhythm, checkpoint-compatible marker, wave approaches and a wrong asset binding. Compare missing profile data, optional-content downgrade and hard rejection. |
| `GirlSavior.ExpeditionRuntimeGeneration.CheckpointRoundTrip` | Run the specific [checkpoint matrix](CheckpointAndContinue.md#implementation-order-and-checks) with 31/32/33/49/50/51 as **total physical rooms**. Legacy fixtures read through 32 and retain their original format behavior. The new record reopens 50, including a 19/23 full-path example, and rejects 51. Inject malformed lengths before allocating, missing assets and incompatible revisions, changed generator/level limits, a stale arrival world and lost verification readback. |

For each enabled profile, run a fixed `0–999` seed sweep at its intended sizes and endpoints. Add targeted sets at supported threshold neighbors where fixture roles actually differ. Report distributions of target vs actual size, floor and route variety, side-role outcomes conditional on eligibility, unavailable content, bounded retries and fallbacks. Include candidate-digest pairs for same-input reproduction and before/after geometry preference; preserve actual fail witnesses. Verify probabilities analytically on the finite draw space, then compare observed accepted outcomes and eligibility losses separately. Do not equate diversity with the number of seeds or silently drop failed candidates from operational rates.

<a id="table-and-world-witnesses"></a>

## Step 40 · Table and world witnesses

| Starting fixture and action | Observable pass |
| --- | --- |
| Fresh Liora attempt visiting the ordinary Table | The missing committed lesson selects the intentional authored route. After its qualifying checkpoint, a new attempt on an equivalent isolated campaign opens normal generation with the accepted compact lengths. |
| Post-lesson Liora, branches played on separate equivalent inputs | Each full route meets at the same target, both retreat routes work with the final gate closed, and a required puzzle gate stays distinct. Rescue unlocks final traversal and settles once. Record the leg played and the exact opening. |
| Borderland Recon with its normal access and two landmark bindings | Pass the landmarks in order, retreat before the second, then reach and deliver both in a separate run. Wrong actor/order leaves the target gate shut. Stale or new access rules do not change an already committed checkpoint identity. |
| Cold Continue from both entry points | Each enters the exact compact route and saved marker with original identity, gates, goals and bag. Both cold readers work from equivalent save copies. Initial bank bytes remain the same before/after a successful read-only resume with no advancement. Compare authored, pre-block generated and new runtime records. |
| Missing asset or bad candidate, then valid same-card fallback | Ordinary launch preflight holds or selects only the admitted fallback. A missing fallback keeps player selections. Probe a removed gate or held nav readiness in the destination and an initial checkpoint failure after geometry. No active run, new history or reward is visible before successful publication. Errors after travel enter supported Camp recovery. |

<a id="long-route-matrix"></a>

## Step 41 · Long route matrix

Use the [GDD 50-room witness](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#expedition-map-50) as the reference for a 19-room quiet route, a 23-room risk route and four returnable spurs. The 32- and 33-room save cases are separate layouts at the legacy boundary. Preserve a data-only full-quota witness and a playable long asset witness with the content qualified in Step 41. Do not count three trap varieties as live if the cooked profile has only the first one ready.

| Play and save action | Required proof |
| --- | --- |
| Start via Table with a regular opted-in 50-room profile | Actual map contains 50 unique room instances, asymmetric main legs, two shared campfires, correct marked goal, and one guaranteed side puzzle. Support at least one witness with a rolled elite and a mini-boss. Record fixture seed and check profile selection without changing player entry flow. |
| Traverse from fork through both legs and from the farthest optional branch back to early exit | Narrate route choice from the actual gameplay camera under the base Torch. Probe cross-seam floor, collision, nav and gate state. With dash unavailable the early route still works, including during an unfinished trial. Verify access changes only at the intended puzzle/goal gate transitions. |
| Save midway through two or more different systems | Choose supported checkpoints for separate cold readbacks: one live side encounter after withdrawal, two puzzle instances in different states, one trap with persisted bypass/mechanism, and campfires in different phases. Confirm exact source IDs, markers, visited rooms, current door and threat state, original award choices and visible feedback. Use separate fixture copies if trials are mutually exclusive. |
| Win and restore before and after the reward | After each confirmed kill quit to menu immediately without walking away or entering another room. Cold Continue lands on the verified victory marker by that room's return doorway. An elite stays defeated and its direct award occurs once. A mini-boss stays defeated with an unclaimed chest, then with one opened chest and exactly the corresponding bag delta. Inject failed or uncertain bank writes at victory and claim. Verify the supported retry or rollback boundary. Hunt's real marked goal remains unchanged when an optional battle is won. |
| Complete or fail from known snapshots | Separate early exit with incomplete objective, final extraction after full objective, and defeat. Cold-reopen Camp results and check one terminal receipt with matching losses and rewards after an exact retry. Earlier active-run saves remain compatible when module or profile catalogs have newer eligible additions. |

Capture process opening, template data preflight, graph/fit, spawn/materialization, nav wait, initial live commit, later checkpoint write and cold decode separately. Compare the compact control and cold/warm long witness in the same build. Record distributions, especially tails and watchdog failures, plus navigation bounds, memory and encoded record sizes. An upper search count and readiness budget require actual Step 41 measurements before enabling the long profile. [Performance budget](../../OpenItems/GS-043-GraphicsPerformanceBudget.md)

<a id="rollout-and-closeout"></a>

## Step 42 · Rollout and closeout

Use rendered PIE and cooked Win64 Development through ordinary production card policies on isolated QA fixtures. Cover seven cards plus two owned-location replay modes: Liora, Starting Region Gathering, Borderland Gathering, shotgun search, rifle search, the Stonebreaker Hunt, Borderland Recon, and Gathering after each weapon unlock. Keep the two legacy fallback policies of multi-policy cards available for their matching runs. Show current-card lengths before/after the new planner. With live objectives, test both successful final return and early retreat where expected. In the weapon replay modes verify the owned weapon does not appear and settlement follows Gathering. Check the distinct initial authored lesson and retained fixed test behavior separately.

For checkpoint capacity, launch three separate cooked validation profiles from the normal Table at 32, 33 and 50 total physical rooms. Take an actual gameplay checkpoint on each, exit the process, and restore each via Main Menu and Table from equivalent save copies. Compare exact run and checkpoint marker, all placements and transformations, itineraries, active passages and sources, gate flags and saved player/encounter/reward state. Pair the new 32-room case with a verified legacy-format witness to prove that living compatibility remains intact. Complete the long witness and retain one missing or incompatible cooked-dependency case with a verified retry after restoring the compatible dependency. Approve current-card rollout and long-profile activation separately. Record unsupported content or a failed required check as open and leave the affected profile in its existing supported policy.

Create an `Execution.md` for the actual run in the plan package. Record target build, test counts, output paths, acceptance and any separate playtest observations. Keep exact old-version compatibility and diagnostics fixtures with archived evidence. On recorded player acceptance, apply the [step-specific test build cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance) and migrate accepted scope to the playable baseline. Update the linked open items with outcomes and remaining checks.

## Required skills

- `ue-testing-debugging` and `ue-run-tests` for failure injection, current builds and recorded reports.
- `ue-pie-python`, `girlsavior-expedition-content-validation` and `ue5-performance-packaging` for rendered and cooked witnesses, dependency closure and run phase timing.
- `girlsavior-expedition-pacing` and `girlsavior-expedition-world-assembly` for branch readability, live traversal and meaningful route choice.
