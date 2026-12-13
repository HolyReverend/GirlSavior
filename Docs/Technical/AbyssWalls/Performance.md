# Step 44 wall cost · 13 December 2026

[Acceptance](Execution.md#acceptance) · [Graphics budget](../../OpenItems/GS-043-GraphicsPerformanceBudget.md)

## Method

One instrumented Win64 Development executable on a Ryzen 7 9700X and RTX 5080, DX12 SM6, offscreen 2560 × 1440 at 100% screen percentage, Lumen Lite settings (GI 1, reflections 1), dynamic resolution, VSync and frame limit disabled. The generated Camp Table probe selected Rescue.Liora seed 0, 16 rooms. Both branches use the same floor, lighting, gameplay collision, updated gate and camera code. The baseline skips the wall installer, leaving the authored cube walls and their original materials. The treatment installs the full procedural geometry, shader and probes. The comparison covers their combined effect. Both processes load the same libraries and material defaults.

Separate warm-up runs captured the views below. Measured runs used no screenshots. Each process visited the same four stationary views in Supply.Entry under the base Torch. At each pose discard 300 frames for settling, then collect 600. The timing probe uses real elapsed time between core ticks and Unreal's RHI GPU frame cycles. Game thread and GPU work can overlap. The memory sample uses process working set once per pose and cannot distinguish wall allocations from other process memory. Setup sums the synchronous installer durations across all rooms, excluding deferred GPU work and the rest of loading.

| Pose | Authored cubes | Procedural |
| --- | --- | --- |
| Centre | [Before](../../../GirlSavior/Saved/AbyssWalls44/Bench/OldPhoto/User/Saved/Pose0.png) | [After](../../../GirlSavior/Saved/AbyssWalls44/Bench/NewPhoto/User/Saved/Pose0.png) |
| Rear wall | [Before](../../../GirlSavior/Saved/AbyssWalls44/Bench/OldPhoto/User/Saved/Pose1.png) | [After](../../../GirlSavior/Saved/AbyssWalls44/Bench/NewPhoto/User/Saved/Pose1.png) |
| Foreground cut | [Before](../../../GirlSavior/Saved/AbyssWalls44/Bench/OldPhoto/User/Saved/Pose2.png) | [After](../../../GirlSavior/Saved/AbyssWalls44/Bench/NewPhoto/User/Saved/Pose2.png) |
| Passage | [Before](../../../GirlSavior/Saved/AbyssWalls44/Bench/OldPhoto/User/Saved/Pose3.png) | [After](../../../GirlSavior/Saved/AbyssWalls44/Bench/NewPhoto/User/Saved/Pose3.png) |

[Run harness](../../../GirlSavior/Saved/AbyssWalls44/Bench/Run.ps1) · [Aggregation](../../../GirlSavior/Saved/AbyssWalls44/Bench/Stats.py) · [Instrumented probe](../../../GirlSavior/Saved/AbyssWalls44/Bench/Instrumented/GeneratedExpeditionPIEProbe.cpp). Temporary executable SHA-256 `5DA6DADE60C40A0CE7F78D9F34A10A2E2994C4930CF8406278E2CD1A3B442EE8`. Original and instrumented source snapshots are in `GirlSavior/Saved/AbyssWalls44/Bench`. Production files were restored byte for byte. To repeat, rebuild the instrumented snapshot with the step 44 packaging script and output root PackageBench, and run in fresh profile directories.

## Results

[Raw run summaries](../../../GirlSavior/Saved/AbyssWalls44/Bench/Results.json). Order Old1, New1, New2, Old2, New3, Old3, Old4, New4. All eight exited 0 with matching measured camera and hero poses. Each column averages four per-run statistics, with 9,600 frames per configuration. FPS is the mean of per-run rates. P95 is the time below which 95% of frames completed.

| View | Old ms | New ms | Extra ms | Old FPS | New FPS | Extra GPU ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Centre | 4.572 | 4.790 | 0.218 | 218.8 | 208.8 | 0.165 |
| Rear wall | 4.205 | 4.988 | 0.782 | 237.8 | 200.5 | 0.630 |
| Foreground cut | 4.331 | 4.522 | 0.191 | 230.9 | 221.3 | 0.078 |
| Passage | 4.394 | 4.993 | 0.599 | 227.7 | 200.3 | 0.462 |
| Equal-weight total | 4.376 | 4.823 | 0.448 | 228.6 | 207.4 | 0.334 |

The mean frame interval rose 10.2% and throughput fell 9.3%. P95 went from 5.32 to 5.84 ms. GPU time rose from 3.47 to 3.80 ms. Game-thread timing was similar at 1.03 and 1.01 ms. The biggest change occurred with a large area of lit masonry visible. Isolate shader, shadows and geometry in separate tests before attributing cost to any one of them.

The installer added 115.8 ms once per 16-room departure, about 7.2 ms per room. The new runs ranged from 114.9 to 116.5 ms. The process working set averaged 1,460 versus 1,567 MiB, an estimated 107 MiB increase. VRAM was not measured. These stationary results exclude combat pressure, window presentation and target hardware. Preserve the same poses for future comparisons and retest on the [target GPUs](../../OpenItems/GS-043-GraphicsPerformanceBudget.md).
