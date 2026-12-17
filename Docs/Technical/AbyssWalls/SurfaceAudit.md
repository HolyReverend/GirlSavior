# Abyss surfaces · 15 December 2026

[Archived sources and staging instructions](../../../GirlSavior/Tests/ProceduralObjects/README.md). The Saved paths below describe the original run directories.

## Round handles and stone wear

This follow-up supersedes the earlier ring and wall finish. The timing figures below describe the preceding audit. [Seven matched views](../../../GirlSavior/Tests/ProceduralObjects/Results/RingStone15/Compare.html) compare the same camera transforms, field of view, Torch positions and capture dimensions in the [original](../../../GirlSavior/Tests/ProceduralObjects/Results/RingStone15/PIE/Before/Result.json) and [revised](../../../GirlSavior/Tests/ProceduralObjects/Results/RingStone15/PIE/Matched/Result.json) seed-0 scene. The [independent PIE check](../../../GirlSavior/Tests/ProceduralObjects/Results/RingStone15/PIE/After/Case.json) also passed at a different window size.

The old 12-sided handles had separate face normals and two edge tints across a diamond profile. [Round tubes](../AbyssDoors/Recipe.md) carry continuous highlights at both light positions. The sampled gate kept 4,816 triangles and one section, with 9,760 → 8,032 vertices. Peak counts over 64 seeds changed from 4,960 to 4,896 triangles and 10,048 to 8,192 vertices. The [wall finish](Surface.md#wear-at-close-range) breaks up rectangular wear with a rotated fine layer and less regular pits. The new layer adds shader arithmetic. No new texture, section or wall geometry was added.

The [Editor build](../../../GirlSavior/Tests/ProceduralObjects/Results/RingStone15/Build1.log), [seven tests](../../../GirlSavior/Tests/ProceduralObjects/Results/RingStone15/Tests1-Report/index.json), [material readback](../../../GirlSavior/Tests/ProceduralObjects/Results/RingStone15/Verify1.log) and [Win64 Development package](../../../GirlSavior/Tests/ProceduralObjects/Results/RingStone15/Package.log) passed. The [older fixture](../../../GirlSavior/Tests/ProceduralObjects/Results/RingStone15/PIE/FinalGame/Game.log) logged two bag display-name read errors. A [clean profile](../../../GirlSavior/Tests/ProceduralObjects/Results/RingStone15/CleanGame/Game.log) reached the 16-room route without those errors. Opening and closing were staged in PIE. Frame cost and memory were not remeasured for this follow-up.

## Earlier audit

Review the installed floor, walls and sliding gate against the procedural object skill. Preserve authored silhouettes, route, collision, saves and light settings. Compare visual changes, triangle counts, memory, installation and frame cost in a matched Win64 scene.

Baseline `78e15e9257fbbfe6cca5ce5a89b8f88fcb59abca` had no tracked Unreal changes. Local skill edits and unrelated untracked art, archive and Python files predated the audit. The procedural objects specialist reviewed the geometry. The primary owns integration, temporary instrumentation, authoring and the comparison under `GirlSavior/Saved/SurfaceAudit15/`.

## What changed

The [wall shader](../../../GirlSavior/Tests/AbyssWall.ush) uses a darker stone tint and derives shallow relief from grain, tool marks and chipped areas. The [door shader](../../../GirlSavior/Tests/AbyssDoor.ush) separates iron straps from the warmer boards, filters the engraving edge and gives the incisions depth under the moving light. Both share the editable [relief control](Surface.md#surface-relief). The floor already had contact shading, distance-filtered joints, relief normals and variable roughness. Its [slab and material](../AbyssFloor/Stone.md) remain unchanged. Preserve hard masonry facets, the 15-chord arch, the rings' diamond sections and the leaf travel limits.

[Compare six matching views](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/Compare.html) · [Capture regions and hashes](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/Shots.json)

| Torch view | Baseline | Revised | Read at play distance |
| --- | --- | --- | --- |
| Wall | [Before](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/BeforePhoto/User/Saved/Pose1.png) | [After](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/AfterFinalPhoto/User/Saved/Pose1.png) | Tool marks read more clearly on the flank. The centre remains bright close to the hero. |
| Gate | [Before](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/BeforePhoto/User/Saved/Pose4.png) | [After](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/AfterFinalPhoto/User/Saved/Pose4.png) | The straps separate from the boards. Rings and the split foot still draw the eye. |
| Floor | [Before](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/BeforePhoto/User/Saved/Pose0.png) | [After](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/AfterFinalPhoto/User/Saved/Pose0.png) | Mean greyscale in the control patch stayed at 175.21 out of 255. |

In the matched wall patch at x 1195–1649, y 210–584, the fraction of screenshot pixels with 8-bit greyscale at least 240 fell from 19.50% to 9.86%. This describes a bright patch in one shot. It does not measure HDR clipping or player recognition.

## Geometry and memory

| Installed in 16 rooms | Triangles before → after | Vertices before → after | Measured storage before → after |
| --- | ---: | ---: | ---: |
| 64 wall sections | 252,712 → 252,712 | 505,424 → 505,424 | 80,064,360 → 80,064,360 B |
| 16 floor slabs | 768 → 768 | 864 → 864 | 8,472 → 8,472 B shared |
| One gate | 4,816 → 4,816 | 9,760 → 9,760 | 1,548,152 → 1,548,152 B |

Wall and gate figures sum allocated CPU vertex and index arrays of installed procedural sections. Floor counts repeat LOD0 at every placement. The shared static mesh reports its exclusive resource size once. These measures exclude component overhead and do not establish total VRAM. Visibility and shadow passes affect actual draw cost.

The cooked material files including fallback and instances totalled 73,244 → 74,621 bytes before container compression. The project's SM6 shader archive grew from 23,376,110 to 23,379,062 bytes, with 2,398 unique shaders in both cooks. SM5 grew by 320 bytes. Archive sizes measure storage, separately from runtime memory.

## Timing method

Win64 Development, Ryzen 7 9700X, RTX 5080, DX12 SM6, offscreen 2560 × 1440 at 100%, GI and reflections 1, uncapped, VSync and dynamic resolution off. Generated Rescue.Liora seed 0 from the Camp Table in fresh profiles. The probe positions the pawn in six stationary views. The two gate views use controlled positioning on opposite sides. On the sixth view the Storage room deploys two enemies. Report that view separately from the five quiet ones. Discard 300 frames per view, measure the next 600. Separate photo runs never enter the timing means.

Use the [launch script](../../../GirlSavior/Tests/ProceduralObjects/SurfaceAudit15/Run.ps1), [probe snapshot](../../../GirlSavior/Tests/ProceduralObjects/SurfaceAudit15/Instrumented/GeneratedExpeditionPIEProbe.cpp), [installation counters](../../../GirlSavior/Tests/ProceduralObjects/SurfaceAudit15/Instrumented/GirlSaviorExpeditionLayoutMaterializer.cpp) and [aggregation](../../../GirlSavior/Tests/ProceduralObjects/SurfaceAudit15/Stats.py). Synchronous setup sums the floor configuration, wall installation and gate installation calls only. GPU upload and the rest of route loading are outside that interval. Working set samples cover the whole process once per view.

## Results

[Raw measurements and means](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/Results.json). Run order ABBA BAAB, A baseline and B revised. Each build contributes 14,400 measured frames. Average the four process means and four per-run 95th percentiles. Result keys 0–5 are individual views, 6 combines all six, and 7 covers the five quiet views.

| Metric | Baseline | Revised | Change |
| --- | ---: | ---: | ---: |
| Frame interval across all views | 5.020 ms | 5.033 ms | +0.013 ms |
| Frame p95 | 6.025 ms | 6.022 ms | −0.003 ms |
| GPU frame | 3.977 ms | 3.985 ms | +0.008 ms |
| Game thread | 1.101 ms | 1.107 ms | +0.006 ms |
| Five quiet views | 4.907 ms | 4.925 ms | +0.018 ms |
| Rear wall | 4.955 ms | 5.033 ms | +0.078 ms |
| Closed gate, visible face | 5.052 ms | 5.049 ms | −0.003 ms |
| Gate foreground, two enemies | 5.582 ms | 5.572 ms | −0.010 ms |
| Process working set | 1,586.8 MiB | 1,557.7 MiB | −29.0 MiB |
| Floor setup, 16 rooms | 0.130 ms | 0.135 ms | +0.004 ms |
| Wall setup, 16 rooms | 109.13 ms | 112.08 ms | +2.95 ms |
| Gate installation | 2.30 ms | 2.24 ms | −0.06 ms |
| Combined setup | 111.56 ms | 114.46 ms | +2.90 ms |

Mean frame interval rose 0.27%. Both versions used about 30% of a 16.67 ms frame on this machine. The run means overlapped (4.957–5.063 vs 4.974–5.099 ms), as did the installation ranges (107.1–114.8 vs 111.5–119.2 ms). There is no clear evidence of a stable frame penalty or RAM saving. Even the unchanged floor view moved by +0.161 ms. The two-enemy view is not a dense combat benchmark. [Target GPU checks](../../OpenItems/GS-043-GraphicsPerformanceBudget.md) and [player readability](../../OpenItems/GS-009-ArtDirection.md) remain open.

## Verification

The [Editor build](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/Build1.log) and [seven focused tests](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/Native1-Report/index.json) passed, including an incompatible gate reserve with the editable fallback still bound. The [second authoring pass](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/Material2.log) and [fresh readback](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/Verify2.log) checked the named height output, instance parents and bindings across seven catalogs, ten referenced classes and sixteen modules. An independent review prompted the output pin check because a different scalar could come from the same node.

The first candidate cook predated the rebuilt Editor defaults. The game launched with the main gate intact but [could not resolve the fallback instance](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/AfterPhoto/Game.log). Exclude that build and photo run. Rebuild Editor first, then run `GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -OutputRoot GirlSavior/Saved/SurfaceAudit15/Final -CookCacheRoot GirlSavior/Saved/RuntimeExpeditionGeneration/38/DDC` with a fresh output directory for each repeat. [Baseline build](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/Before.log) · [Final cook](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/Final.log) · [Final launch](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/AfterFinalPhoto/Game.log). The final cook includes both panel assets. Temporary instrumentation was removed after packaging.

The [ordinary Game rebuild](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/RestoredGame.log) succeeded after byte-for-byte restoration of the three instrumented files. The added material input uses existing mesh data. No additional runtime components, texture allocations, per-frame callbacks or changes to gate collision and persistence were introduced.

The [PIE trace](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/PIE/SurfaceGateSeed0/Result.json) records the Table departure and the gate with 4,816 triangles. The opening comparison uses controlled camera placement, slow motion and `SetOpen`. Both sides returned to the closed state with unchanged save bytes. The cold startup floor shot missed its capture deadline. Use the matched Win64 pair above for the floor.

| PIE view | Closed | Opening | Open |
| --- | --- | --- | --- |
| Near | [Closed](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/PIE/SurfaceGateSeed0/NearStagedClosed.png) | [Moving](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/PIE/SurfaceGateSeed0/NearStagedPartOpen.png) | [Clear](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/PIE/SurfaceGateSeed0/NearStagedOpen.png) |
| Rear | [Closed](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/PIE/SurfaceGateSeed0/RearStagedClosed.png) | [Moving](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/PIE/SurfaceGateSeed0/RearStagedPartOpen.png) | [Clear](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/PIE/SurfaceGateSeed0/RearStagedOpen.png) |

The [rendered QA case](../../../GirlSavior/Tests/ProceduralObjects/Results/SurfaceAudit15/PIE/SurfaceGateSeed0/Case.json) completed with exit 0. The pawn stopped 54.14 cm from the closed joint and retreated along the Quiet branch to early extraction. Exclude the 650 cm approach shot because it captured the editor viewport. The separate mapped action observer was inconclusive. The staged motion does not verify a natural objective unlock. No Shipping, dedicated VRAM, or target GPU run was performed.
