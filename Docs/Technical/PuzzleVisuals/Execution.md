# Step 47 execution · 14 December 2026

## Baseline and scope

Started on main at `1146380`. The untracked archive, Blender work folders, hero reference and Python cache predate the task. The user authorized the plan followed by implementation of current puzzle art. Inspection confirmed both fixed puzzle bindings and generated Three Chests and Magic Mirrors. No new puzzle rules or save migration are required.

## Work units

| Work | Owner | Status |
| --- | --- | --- |
| Scope, recipe and verification plan | Primary | Written before implementation |
| Shared surface, upload and tests | Primary | Implemented. Both new Automation tests passed in the full suite. |
| Door, vase, chest and mirror recipes | Unreal procedural objects | Implemented including optical path geometry. |
| Musical recipes and state binding | Unreal procedural objects | Implemented both admitted tiers. |
| Fixed and generated non-musical binding | Bounded worker and primary | Integrated. Independent review identified the foreground relief defect. Camera hiding, restoration and mid-travel checks passed after correction. |
| Editor, cooked and player verification | Primary and Unreal QA | Full suite and cooked gameplay passed. Player accepted all four families on 14 December 2026. |

## Player revision · curved vase and soft light

The player approved the plates and chests and requested smoother pottery and a light shaft with dim spill. The [Editor build](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/Editor1.log), [shader readback](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/Verify1.log) and [Win64 Development package](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/Build1.stdout) passed. The [full run](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/Full1/Report/index.json) exited 0 with 252 successes including 20 with warnings. Both puzzle visual tests passed cleanly. The sampled intact vase now has 2,506 triangles. The 32-triangle shaft covers the same optical endpoints. Game executable SHA-256 `4E4E50C10D9BC63160789704D2613E34519691613DC9BBC58A053CC97748C5CF`.

The [mirror run](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/QA/Mirrors-A/Result.json) recorded two active local lights at the start and three when A linked to B. The [first miss](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/QA/Mirrors-A/ApproachBaseTorchScene.png) and [second miss](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/QA/Mirrors-A/WrongBeamAOnlyScene.png) dissipate into the room. The [completed path](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/QA/Mirrors-A/SolvedUnclaimedBaseTorchScene.png) holds to the receiver. Across those 1280 × 720 frames and B-first, a two-pixel sampling grid on the floor below the hero (x 426–834, y 448–586) found zero of 14,350 samples per frame with all RGB channels at least 250. The Torch and luminous receiver still have bright highlights. This is a local clipping check at the sampled camera position.

The revised [vase approach](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/QA/Gate-Vase-A/IntactVaseAtPlayDistance.png) at 212 cm shows the rounded body and handles under the base Torch. Compare the [earlier form](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Gate-PIE-PanelFinal/IntactVaseAtPlayDistance.png) from the same route. [Rendered gate check](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/QA/Gate-Vase-A/Verdict.json) and [packaged mirrors](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Mirrors-Win64-SoftShaft/Timeline.txt) passed. The manual launchers entered all four unsolved rooms on the revised archive.

Cold PIE restored [partial alignment](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/QA/Mirrors-ColdPartial-A/Result.json) with two active lights and a hidden reward. [Solved alignment](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/QA/Mirrors-ColdSolved-A/Result.json) restored three lights, a filled receiver and an unopened reward. Neither resume changed either bank.

## Initial geometry and regression checks

The first recipe run covered 19 mesh parts. Repeating each seed produced identical buffers. Changing the seed altered all 19 meshes in the sample. The fixed optical rods use the recorded lengths. [Recipe log](../../../GirlSavior/Saved/PuzzleVisuals47/Tests1/Tests.log)

| Sample | Triangles in the new sections |
| --- | ---: |
| Door, both halves | 2,064 |
| Request, intact vase, broken vase | 366, 1,058, 416 |
| Plate base plus moving top, I and III | 624, 752 |
| Resonator, I and III | 1,280, 2,880 |
| Tooth, seal, strap, comparison plaque and revealed mimic parts | 127, 384, 400, 496, 340 |
| Mirror, source, empty socket, filled socket and each beam | 1,278, 852, 668, 768, 32 |

Counts exclude the shared gate, Step 46 chest cases and lids and existing instanced gameplay signs. One section per generated moving or replaceable part. The review traced transient meshes, weak side-challenge references, fallback meshes, actor teardown, repeated binding and the first-error timer. Actors own the new components. The camera clears both reliefs independently of gate travel. At 0.175 seconds the two halves move 130.5 cm in opposite directions, matching the eased 174 cm travel. A first test incorrectly expected `IsVisible()` to return true on a component hidden in game. The corrected test checks the closed state before and after the camera clears, then the parked and restored poses. [First full report](../../../GirlSavior/Saved/PuzzleVisuals47/Full/Report/index.json) · [Corrected run](../../../GirlSavior/Saved/PuzzleVisuals47/Full2/Report/index.json)

## Reproduction

Build `GirlSaviorEditor Win64 Development` with the installed 5.9.0 UBT and MSVC 14.50. Run UnrealEditor-Cmd with `-unattended -NullRHI -GirlSaviorStep39ReadLegacyBanks -ExecCmds="Automation RunTests GirlSavior." -TestExit="Automation Test Queue Empty"` and isolated UserDir, log and ReportExportPath. Follow [material authoring](Binding.md#authoring-and-packaging) before packaging. The initial Win64 build flagged a parameter hiding an actor field. The renamed parameter compiled in both targets.

From the project root run `GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -OutputRoot GirlSavior/Saved/PuzzleVisuals47/Package3 -CookCacheRoot GirlSavior/Saved/RuntimeExpeditionGeneration/38/DDC`. Earlier runs used `Package` and `Package2`. All three output roots contain disposable Win64Development archives, cook and stage trees. Keep the logs, captures, reports and fixed test banks outside them for [acceptance cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance).

## Required skills

`stage-orchestrator` tracks integration and evidence. `girlsavior-visual-review` distinguishes a rendered check from a human playtest.

## Manual launchers

The original Play folder targeted the updated [Win64 Development build](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/Build1.stdout). Both sets of launchers were removed after acceptance. Reproduce the package with the command below using output root `GirlSavior/Saved/PuzzleVisuals47/Polish/Build1`. Each launcher set a separate test profile and a fresh user directory, started the saved Camp Table and released control in an unsolved room. The Development Table probe stops its ticker after confirming active input and the correct room.

| Launcher | Table scenario and manual setting | Verified arrival |
| --- | --- | --- |
| 01 Capricious Door | PuzzleFallback, GateI, Door | [Request plaque](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/LaunchCheck1/01.log) |
| 02 Musical Plates | PuzzleSideWitness, SideIII, Plates | [Resonator](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/LaunchCheck1/02.log) |
| 03 Three Chests | Generated Gathering, length level 10, seed 1, ThreeChests | [First puzzle detour](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/LaunchCheck1/03.log) |
| 04 Magic Mirrors | Generated Gathering, length level 10, seed 5, MagicMirrors | [Mirror room](../../../GirlSavior/Saved/PuzzleVisuals47/Polish/LaunchCheck1/04.log) |

The four offscreen launches used the arguments from each script with isolated logs, muted audio and a 30 FPS cap. Verification stopped after arrival. Full interaction runs below used the preceding test builds.

## Integrated checks

The [final Editor build](../../../GirlSavior/Saved/PuzzleVisuals47/EditorBuild5.log) and [Win64 Development package](../../../GirlSavior/Saved/PuzzleVisuals47/Package3.stdout) passed. The [full suite](../../../GirlSavior/Saved/PuzzleVisuals47/Full4/Report/index.json) exited 0 with 232 clean successes and 20 successes with warnings, zero failed or unfinished. Both new tests passed cleanly. The startup log includes two generic condition messages before engine initialization and discovery. The cook reported one filesystem cache deprecation. [Final graph readback](../../../GirlSavior/Saved/PuzzleVisuals47/VerifyMaterial5/Tests.log) checked the saved shader source, outputs, palette, UVs and per-component seed. Material compilation requires a renderer. The NullRHI write attempt stopped at recompile, then [D3D11 authoring](../../../GirlSavior/Saved/PuzzleVisuals47/Material5.log) succeeded.

Editor DLL SHA-256 `12A2CBD8F0871D392FD00AD142791CC0941031ADAF6A05898385CB3D13F68128`. Package3 game executable SHA-256 `2F6DAF5FE87EB074BFF5E16D909DF2A26D34CA1948D22B430A850C9C5EC0A63D`. The [first archive](../../../GirlSavior/Saved/PuzzleVisuals47/Package.stdout) covers the fixed rescue fixtures and Three Chests. Package2 changes the mirror glass shading and the shadow setting for the active rays. Package3 installs the Step 45 double gate behind the relief in the authored rescue fixture. The 20 warning-bearing test names match the [Step 46 baseline](../../../GirlSavior/Saved/AbyssChests46/Full2/Report/index.json).

### Fixed rescue and musical playback

The muted D3D11 tests selected the fixed route at the Camp Table with a fresh profile, 1280 × 720, controlled enemies and mapped interactions. [Side-by-side comparison](../../../GirlSavior/Saved/PuzzleVisuals47/FixedComparison.png) shows the archived Step 15 fixtures on the left and Step 47 on the right, top to bottom Door I, Plates I and Plates III. The earlier renders predate changes to the room lighting. Use these pairs for shape and clue comparisons. The fixed fixtures retain their original walls.

- [Door I](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Gate-Win64-A/Timeline.txt) blocked walking, allowed retreat before solving and opened on vase interaction. The hero crossed before claiming three threads once. In the first archive the [request position](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Gate-Win64-A/15B-PuzzleRequest.png) shows the raised brow, frown, sign and line to the urn. At [direct contact](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Gate-Win64-A/15B-PuzzleGateClosed.png) the Torch washes out the centre of the face.
- [Plates I](../../../GirlSavior/Saved/PuzzleVisuals47/QA/SideI-Win64-A/Timeline.txt) and [Plates III](../../../GirlSavior/Saved/PuzzleVisuals47/QA/SideIII-Win64-A/Timeline.txt) passed grounded input, failed attempts, immediate retry, return and single award. Tier I reset partial input on leaving. The [pinned III hint](../../../GirlSavior/Saved/PuzzleVisuals47/QA/SideIII-Win64-A/15C-MusicalPlatesHint.png) shows both phrases, the last missed slot and a cross on the floor. The Torch can overlap the triangle during initial playback.
- [Rendered PIE III](../../../GirlSavior/Saved/PuzzleVisuals47/QA/SideIII-PIE-Final/Result.json) found four beds, four moving tops and one resonator before and after the solution, each with a single puzzle material section, collision disabled and overlap generation off. [Pinned row](../../../GirlSavior/Saved/PuzzleVisuals47/QA/SideIII-PIE-Final/PinnedHintGeometry.png). The [separate skip run](../../../GirlSavior/Saved/PuzzleVisuals47/QA/SkipIII-Win64-A/Timeline.txt) completed the rescue and returned to Camp without entering the puzzle.

### Generated challenges

The Table dispatched Gathering with a Development length-selection override of 10, 33 rooms and a 950 cm Torch. The PIE harness staged the approach, walked a connecting seam and exercised the interaction with mapped input, recording the active components and save banks. The native packaged action probe uses controlled positioning. The cold Win64 runs opened the Main Menu in separate test profiles copied from snapshots. They reached the matching marker and held the expedition paused with unchanged banks.

- Seed 1, Three Chests. [PIE samples](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Chests-PIE-D/Result.json) show the [three clues](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Chests-PIE-D/ApproachBaseTorch.png), [revealed mimic](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Chests-PIE-D/WrongChestMimic.png), second wrong choice and [closed reward](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Chests-PIE-D/SolvedUnclaimedBaseTorch.png) after the full seal. The reward refused a repeat. [Cooked interaction](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Chests-Win64-A/Timeline.txt) · [Partial](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Chests-ColdWin64-Partial/Timeline.txt) · [Solved](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Chests-ColdWin64-Solved/Timeline.txt) · [Claimed](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Chests-ColdWin64-Claimed/Timeline.txt).
- Seed 5, Magic Mirrors. [PIE sequence](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Mirrors-PIE-A/Result.json) covered B first, turn back, A alone, solve and claim. The first [solved view](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Mirrors-PIE-A/SolvedUnclaimedBaseTorch.png) exposed a shadow from the beam mesh. The beam now casts no shadow and backlit glass has a silver band. [Package2 interaction](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Mirrors-Win64-Final/Timeline.txt) · [Cold Continue after claim](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Mirrors-ColdWin64-FinalNative/Timeline.txt).

The [final PIE run](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Mirrors-PIE-Final/Verdict.json) passed. At the [new approach](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Mirrors-PIE-Final/ApproachBaseTorch.png) both glass surfaces read against the floor, including the backlit one. The [solved path](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Mirrors-PIE-Final/SolvedUnclaimedBaseTorch.png) reaches the filled socket, with the mirrors seen edge-on and no extra dark line on the floor. The HUD overlaps the base of the source at this position. Package2 also reopened the earlier snapshots at [partial](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Mirrors-ColdWin64-Final-Partial/Timeline.txt), [solved](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Mirrors-ColdWin64-Final-Solved/Timeline.txt) and [claimed](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Mirrors-ColdWin64-Final-Claimed/Timeline.txt) progress.

The last archive repeated [Three Chests](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Chests-Win64-Package3/Timeline.txt) and [Magic Mirrors](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Mirrors-Win64-Package3/Timeline.txt). Two fresh rendered Editor processes also resumed at the Camp Table. The [first incorrect chest](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Chests-PIE-ColdPartial/ResumePartialRoomView.png) restored the mimic feet, one open lid, two closed lids and a hidden reward. The [solved mirror room](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Mirrors-PIE-ColdSolved/ResumeSolvedRoomView.png) restored both angles at +45 degrees, the correct three segments, filled receiver and closed reward. Both pairs of bank hashes stayed unchanged.

### Door integration and remaining checks

The fixed world originally retained a blank panel behind the face because the normal seam materializer runs on generated layouts. The authored gate now uses the same procedural leaf assembly. [Final approach](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Gate-PIE-PanelFinal/GateClosedFromPlaque.png) · [Win64 request](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Gate-Win64-PanelFinal/15B-PuzzleRequest.png) · [Win64 traversal and one award](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Gate-Win64-PanelFinal/Timeline.txt).

The [final PIE run](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Gate-PIE-PanelFinal/Verdict.json) exited 0. The [intact vessel](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Gate-PIE-PanelFinal/IntactVaseAtPlayDistance.png) shows the dark zigzag and loop handles. [Fragments during opening](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Gate-PIE-PanelFinal/BrokenVaseAtPlayDistance.png) show the separated face. The [open passage](../../../GirlSavior/Saved/PuzzleVisuals47/QA/Gate-PIE-PanelFinal/GateOpenFromPlaque.png) leaves both halves parked with the reward still closed.

The initial Gate PIE run timed out during a cold shader launch. Two early Three Chests sampling scripts failed before their assertions were complete. The warm runs above supersede these attempts. The extra historical Hunt check stopped before travel from both [Main Menu](../../../GirlSavior/Saved/PuzzleVisuals47/QA/HuntGate-PIE-A/Result.json) and [Camp](../../../GirlSavior/Saved/PuzzleVisuals47/QA/HuntGate-PIE-B/Result.json). Its old generated gate remains unverified. No matched pre-change footage was available for the two generated side challenges. Direct contact glare, first-use readability, sustained combat pressure remain with [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md).

## Player acceptance and cleanup

On 14 December 2026 the player accepted Step 47 after reviewing the smoother vase and soft mirror beams. This completes the visual pass for the four implemented families. [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md) tracks broader playtesting.

Removed all five local Win64 builds, cooked and staged copies, launchers, temporary caches and Intermediate directories under `GirlSavior/Saved/PuzzleVisuals47`. Verified zero remaining executables, package containers, launchers and Intermediate directories. All 121 retained saves matched their original hashes. Logs, manifests, test fixtures and captures remain available. [Cleanup inventory](../../../GirlSavior/Saved/PuzzleVisuals47/Cleaned.txt) · [Save hashes](../../../GirlSavior/Saved/PuzzleVisuals47/RetainedSaveHashes.csv)
