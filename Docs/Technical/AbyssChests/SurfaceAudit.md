# Reward chest review · 15 December 2026

[Archived sources and staging instructions](../../../GirlSavior/Tests/ProceduralObjects/README.md). The Saved paths below describe the original run directories.

Review the six [reward families](Appearance.md) in the shared generated cache. Preserve signs, hidden contents, interaction, rewards, the 105° sweep, the empty pose and silent restore. Check the shared shell used by puzzle clues without changing the encounter. No placement changes or new reward rules.

The starting revision was `78e15e9257fbbfe6cca5ce5a89b8f88fcb59abca` with local skill, gate and masonry changes. Preserve them in both runs. The procedural objects specialist prepares mesh and test changes separately. The primary owns the material, bindings, matched builds and measurements. QA owns the assigned gameplay checks. Evidence root is `GirlSavior/Saved/ChestAudit15/`.

## Visual result

[Compare 16 matched pairs](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/Compare.html) · [Original lineup](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/BeforeWarmPhoto/User/Saved/Pose0.png) · [Revised lineup](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/AfterWarmPhoto/User/Saved/Pose0.png) · [Half open](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/AfterWarmPhoto/User/Saved/Pose1.png) · [Spent](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/AfterWarmPhoto/User/Saved/Pose2.png) · [Second seed](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/AfterWarmPhoto/User/Saved/Pose3.png)

The [surface changes](Appearance.md#hardware-and-wear-after-the-surface-review) make the bronze respond along the curved strap, grip and pin. The [angled grip](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/BeforeWarmPhoto/User/Saved/Pose7.png) became a [continuous tube](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/AfterWarmPhoto/User/Saved/Pose7.png). The [seal](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/AfterWarmPhoto/User/Saved/Pose10.png) has a smoother lip. The square spiral, toothed hoops and pointed ridge remain distinct. The grain on timber runs along the boards. The inset ornament catches directional light on metal. The viewer includes two light positions per detail, with a fixed exposure. The studio floor has visible noise and some detail views crop the feet. Use the full lineup to judge the silhouette.

## Geometry and memory

Each row covers one real cache actor in the same six-object lineup. Positions are split between body and hinged lid. Each actor uses two installed sections with `MI_AbyssChest`. Times are mean construction per object over 128 seeds per launch, excluding component registration.

| Family | Triangles before → after | Vertices before → after | CPU buffers in bytes before → after | Build ms before → after |
| --- | ---: | ---: | ---: | ---: |
| Supply | 1,686 → 1,710 | 3,602 → 3,398 | 571,248 → 542,520 | 0.099 → 0.094 |
| Expedition | 2,062 → 2,382 | 4,406 → 4,182 | 702,264 → 673,528 | 0.124 → 0.140 |
| Final | 2,314 → 2,154 | 4,870 → 4,034 | 774,072 → 647,008 | 0.144 → 0.126 |
| Sealed | 1,602 → 1,682 | 3,476 → 3,424 | 554,296 → 546,088 | 0.096 → 0.102 |
| Puzzle | 1,700 → 1,724 | 3,616 → 3,548 | 575,352 → 567,144 | 0.109 → 0.100 |
| TrapTrial | 1,934 → 1,958 | 4,054 → 3,766 | 647,016 → 597,920 | 0.118 → 0.120 |
| Six combined | 11,298 → 11,610 | 24,024 → 22,352 | 3,824,248 → 3,574,208 | 0.690 → 0.682 |

Shared vertices on smooth surfaces cut CPU vertex and index array allocation by 244.18 KiB even with 312 more triangles. This excludes actor overhead, intermediate buffers and GPU memory. The cooked chest material and instance together grew from 10,381 to 10,564 bytes before container compression. The whole project SM6 shader archive grew by 2,519 bytes. There are no new textures or components.

## Performance

Win64 Development on Ryzen 7 9700X and RTX 5080, offscreen DX12 SM6 at 2560 × 1440, screen percentage 100, GI and reflections 1, no frame cap, dynamic resolution or VSync. A and B used the same six fixed seeds and camera in a studio above ResourceGathering. Each run held the closed, 52.5° and 105° poses for 900 frames each. Discard the first 300 frames per pose. ABBA BAAB yields 7,200 measured frames per build, separate from the photo runs. Average the four process means and four per-run 95th percentiles. GPU and CPU time can overlap.

| Whole studio scene | Original | Revised |
| --- | ---: | ---: |
| Mean frame interval | 6.243 ms | 6.237 ms |
| Frame p95 | 7.181 ms | 7.166 ms |
| GPU | 5.299 ms | 5.309 ms |
| Game thread | 0.985 ms | 0.953 ms |
| Closed | 6.153 ms | 6.033 ms |
| Half open | 6.351 ms | 6.298 ms |
| Open | 6.226 ms | 6.381 ms |
| Initial setup of six including generation and registration | 7.929 ms | 7.476 ms |
| Process working set | 1,447.2 MiB | 1,451.7 MiB |

The mean interval uses 37.4% of a 16.67 ms frame on this machine. Run means overlap (6.128–6.372 vs 6.148–6.397 ms). The open view cost 0.155 ms more in this sample. The overall difference is too small to claim a speedup or a sustained penalty. Working set includes the engine, world and rendering resources. It cannot isolate prop memory. These are held poses, not a frame-time estimate for combat or an animation in progress.

[Raw results and fingerprints](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/Results.json) · [Calculation](../../../GirlSavior/Tests/ProceduralObjects/ChestAudit15/Stats.py) · [Launch script](../../../GirlSavior/Tests/ProceduralObjects/ChestAudit15/Run.ps1) · [Temporary benchmark](../../../GirlSavior/Tests/ProceduralObjects/ChestAudit15/Bench/RewardMeasurement.cpp)

## Verification

The [ordinary Game](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/RestoredGame.log) and [Editor](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/RestoredEditor.log) rebuilds passed without the benchmark. The [full suite](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/All-Report/index.json) then passed 244 clean cases and 20 with warnings, zero failed or unfinished. The two generic condition messages in the [log](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/All.log) precede test discovery. Both chest tests passed cleanly, including the independent checks of the nested arches.

Run `GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -OutputRoot GirlSavior/Saved/ChestAudit15/Final -CookCacheRoot GirlSavior/Saved/RuntimeExpeditionGeneration/38/DDC` with a fresh output directory for each build. Use [Control](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/Control.log) and [Final](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/Final.log) for the comparison. The first attempt in `Before` excluded the Editor test folder from Game and produced no samples. The two measured builds used identical temporary Development instrumentation outside that folder. The original ChestLab and module dependencies were restored and the temporary source removed.

[Material](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/Material1.log) and [cold verification](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/Verify1.log) checked the graph, instance, eleven definitions and cache Blueprint. The [focused tests](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/Tests1-Report/index.json) covered 24 seeds per family, hinge sweep, attachment, material recovery and destruction. The implementation retains the actor's existing transient component lifetime. The [slot repair](Binding.md#instance-verification) reuses both parts. An independent review prompted a further check for both pointed arches at both ends.

In rendered PIE the [first claim](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/QA/NewTable/Result.json) took Gathering from 0/2 to 1/2. Repeat E preserved the bag and banks. [Continue](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/QA/NewContinue/Result.json) kept the first lid open at 105°, with the same mesh and finish, no new feed event and no repeated grant. The shared claim advanced to 2/2 and opened the gate. The optional reward, extraction and settlement succeeded. AI was parked after the first claim and repeat, and after the restore check. The preparation and pause shots showed the editor and are excluded.

[First sign](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/QA/NewTable/EarlyClosedAt240Cm.png) · [Restored](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/QA/NewContinue/EarlyRestoredAt240Cm.png) · [Second sign](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/QA/NewContinue/SharedClosedAt240Cm.png) · [Settlement](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/QA/NewContinue/FinalSettlement.png)

Win64 passed the [baseline](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/QA/BaseGathering/Verdict.json), [revised Table and Continue](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/QA/NewGathering/Verdict.json) and [four launch phases](../../../GirlSavior/Tests/ProceduralObjects/Results/ChestAudit15/QA/NewRoute/Verdict.json). These scripted runs stage some positions. The two Gathering signs remain distinct under the Torch. Shadow still obscures fine side detail. TrapTrial is a studio variant. No Shipping, dedicated VRAM, target hardware, unassisted combat review or new player acceptance.
