# Graphics performance acceptance

Planned measurements. Record the baseline in Win64 on the target hardware with matched builds, save inputs and routes. Use PIE to review framing, poses and overlaps. [Budgets and hardware](../GameDesign/ArtAndPerformance/PerformanceBudget.md) · [GS-043](../OpenItems/GS-043-GraphicsPerformanceBudget.md)

## Capture scenes

| Segment | Entry point | Capture |
| --- | --- | --- |
| Room and door | ExpeditionRoomConnections map, baseline blockout and full-interior variant | Torch, crate and column. Inspect both sides with door open and closed, dash and turn, two visible modules, LOD transitions and foreground fade. |
| Ordinary and dense combat, retreat and re-entry | Table launch into authored RescueLiora13B and RescueLioraGenerated, including seed 6 for the known Ordinary profile. Use the dense [budget scenario](../GameDesign/ArtAndPerformance/SceneBudget.md#расчёты-сцен) separately. | Capture ordinary wave and peak with attacks enabled, projectiles, shots, support, an enemy at the edge of Torch light, retreat and re-entry. Separately capture portal charging and opening under threat, including UI, translucency, lights and zone activity. Use a fixed test profile when a clean campaign lacks the selected abilities. |
| Small campfire | Liora route with the saved campfire | Approach under threat, ignition, overlapping lights, protection boundary, warning, extinguishing and return of threats. |
| Elite and future boss | StonebreakerMixedArena and HuntStonebreaker as control. Add a boss when its test scenario exists. | Capture elite with any permitted entourage and movement between cover. For the boss, capture the phase with the heaviest effect overlap. |
| Starter and occupied Camp | CampPrototype, then a test scene with planned buildings and three heroines | First ignition, expedition return, walking to the Table and under the canopy, dialogue entry and exit, first appearance of a portrait or CG. |
| Long session | Table → generated expedition → return → dialogue, three cycles | Room relaunch, release of former assets, transition RAM/VRAM spikes and any accumulation of sources, effects or ticks. |

Add missing content scenarios as their representative assets become available. Record active enemies, devices, VFX and visible rooms per segment to match load across runs. [14D generated route](../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/Acceptance.md#14d-execution-record) · [Elite Hunt plan](EliteHunt/ImplementationPlan.md) · [Lighting scenes](../GameDesign/Mechanics/Lighting/LightingAcceptance.md)

## Capture protocol

1. Record revision, engine version, executable fingerprint, map and seed, save profile, inputs and route, preset and overrides. Record CPU, exact GPU and VRAM, RAM, SSD, Windows, driver, RHI, output and internal resolution, lighting and tracing modes. Match warmup and power settings. Disable VSync, frame caps, Dynamic Resolution and frame generation for measurements, and set the target render scale to 100%. Check active settings in the packaged build.
2. Run each scenario three times cold and three times warm. Cold means a new process and first content view with normal PSO precache. Run the first-launch scenario separately with a controlled isolated cache and record cache state. Warm means repeat after full loading and first rendering. Use at least 60 seconds per warm gameplay segment. For a short encounter, loop the scenario and mark each repetition. Assess first-use and transition peaks as separate events even when under 60 seconds.
3. Capture frame intervals with light instrumentation first. Repeat the same moments with Unreal Insights, GPU Profiler or the Insights GPU track. Use stat unit, stat gpu, stat RHI and stat streaming to identify costs and capture counters. Check Material Stats, Shader Complexity and Quad Overdraw. Inspect Game, Render, RHI, worker tasks and loading in Insights. On peak frames inspect visible LODs, sections, VSM work, overlapping light volumes and Niagara. [UE profiling](https://dev.epicgames.com/documentation/en-us/unreal-engine/introduction-to-performance-profiling-and-configuration-in-unreal-engine) · [GPUOpen guide](https://gpuopen.com/learn/unreal-engine-performance-guide/)
4. Capture memory at idle, at doors and after transitions, on the first portrait and before and after each cycle. Start Memory Insights with the diagnostic process to see initial allocations. Reconcile RHI and streaming statistics with residency, process usage and the DXGI budget. After warmup, check for persistent mip degradation, evictions and rising usage over cycles. [Memory Insights](https://dev.epicgames.com/documentation/unreal-engine/memory-insights-in-unreal-engine) · [DXGI budget](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_4/ns-dxgi1_4-dxgi_query_video_memory_info)
5. Mark load start, entry readiness, first controllable frame, navigation and collision readiness, theme changes and first presentation of materials and VFX. Check door crossings, re-entry and Camp travel in both directions. Use precache statistics and traces to distinguish PSO work from reads, registration, rendering updates and navigation. Report loading screens and intentional pauses separately with durations. Include first controllable frames and controlled transitions in the gameplay checks. [PSO precaching](https://dev.epicgames.com/documentation/unreal-engine/pso-precaching-for-unreal-engine)

When a generated run crashes, copy its active save-bank pair and graphics settings before resuming the original profile. Keep the crash log and GPU dump with those copies. In an isolated profile, verify that Continue restores the recorded run, seed, and room marker before attempting a visual or frame-time comparison. Returning to Camp can rotate both banks beyond the checkpoint needed for a replay. [Gathering timeout and recovery](GeneratedResourceGathering/Execution.md#player-gpu-timeout-on-2026-12-10)

## Frame checks

Apply each threshold to each gameplay segment of every warm Maximum run at native 1440p on the primary PC. Calculate percentiles from frame intervals.

| Metric | Limit |
| --- | ---: |
| Mean FPS, gameplay frames divided by segment duration | ≥ 60 |
| 1% low, 1000 divided by mean duration of slowest 1% of frames in ms | ≥ 50 FPS |
| Frame time p95 | ≤ 15.0 ms |
| Frame time p99 | ≤ 16.67 ms |
| Frames above 25 ms | At most one per 60 seconds. Count each overrun in a short transition sequence. |
| Longest gameplay frame | ≤ 33.33 ms, including cold controllable transitions after initial loading. |
| GPU and CPU | Within the [thread budgets](../GameDesign/ArtAndPerformance/PerformanceBudget.md). |
| RAM and VRAM | Within [memory limits](../GameDesign/ArtAndPerformance/PerformanceBudget.md#vram-ram-и-счётчики-рендера) and stable over repeats. |

Report threshold misses on cold first presentation separately, including PSO waits and room streaming. If control has resumed, apply the 33.33 ms maximum. Check Low at 1080p on the lower-tier PC. Verify other presets preserve gameplay and visual cues and lower the intended cost. Re-run the key route with the 60 FPS cap and normal display settings to assess perceived hitching. Confirm on the shipping candidate before release.

## Lighting comparison

Match materials, camera, visibility rules, poses, movement and sources. Capture the accepted Lumen Lite configuration first. Verify its effective lighting modes when changing quality or comparing a later candidate. [Lighting baseline](LightingBaseline.md)

When a project pins Unreal scalability groups, load the pins after the engine registers the group callbacks. In UE 5.9 the project `[ConsoleVariables]` section runs at that point. Putting the pins in `[SystemSettings]` made the GI group report Medium at a fresh launch while Final Gather and the reflections allow flag retained constructor defaults. Read back the renderer variables as well as `sg.*` in an ordinary packaged launch with fresh and existing user settings.

Review native-resolution stills and the dash frame sequence. Inspect shadow behind the crate, a control subject hidden by a wall, hero turning, projectile across support effects, arch traversal and an expiring campfire. Reject missed cues, hidden areas exposed and altered protection boundaries. Choose an in-budget option with a visible art improvement. For equivalent results, choose lower critical-path cost. Record Maximum and Low separately.

For a light containment check, confirm that the panel is opaque in the captured view and place a marked subject on the far side. Foreground camera fade can expose the hero through a mechanically closed gate. Capture that camera behavior in a separate take. For hearth visibility, capture the middle of the fade and a settled spent frame as well as the transition, so the viewport and HUD have time to reflect the new state. [Step 25 observations](../../Archive/OldDocs/LightingComparison/Verification.md#rendered-1440p-comparison)

## Content acceptance

| Change | Evidence |
| --- | --- |
| 3D model | Asset category, actual LODs and instances, UVs and texel density, textures and mips, slots, bones and weights, simple collision. Capture the intended room under Torch light and working poses, and check LOD and occlusion. |
| Material | Match the surface and compare with its family baseline. Record samples, slots, Shader Complexity and the target GPU pass at maximum screen coverage. |
| VFX and lighting | Capture isolated playback and overlap with a warning. Record max instances, duration, particles, translucent coverage, emitters and GPU cost. Verify the low-quality variant keeps the cue. |
| Room or Camp | Viewpoint map, both sides of each door, legal rotations, heaviest verified layout, memory and neighboring room activity. Compare minimal and full decor. |
| Portrait, CG or dialogue | 1080p and 1440p frames, cold first view and rapid expression change. Verify background residency, accessible choices and frame on exit. |

During import and catalog intake, export triangle, section, LOD, texture and mip, bone and collision counts per asset path. Flag expensive material modes and maps that exceed their budget classes. Before merging an asset package, retain the static audit and a reproducible route with seed, system counts and logs. After changing lighting, rendering or another significant cost driver, run representative Win64 A/B on the main PC. Keep prior and current values, overrun flag, frames and traces in the assigned review. [Interior asset import](ExpeditionInteriors/AssetProduction.md)

Repeat A/B if the median of three p95 CPU, GPU or frame-time readings worsens by ≥ 0.5 ms or ≥ 5%, if p99 exceeds its limit, if a new long frame appears or if resident memory grows by ≥ 256 MiB. Verify seed, content and actual settings, then identify the responsible pass or event. Reduce coverage and frequency of the most expensive secondary work and capture again. For an exception, log the owner, scenes, perceptible gain, prior and new costs, and the offsetting budget change. Move allocations between categories only after verifying full frame time, memory and readability. [Scene limits](../GameDesign/ArtAndPerformance/SceneBudget.md) · [GS-043](../OpenItems/GS-043-GraphicsPerformanceBudget.md)
