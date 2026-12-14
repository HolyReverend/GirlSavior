# Step 48 execution · 14 December 2026

[Plan](ImplementationPlan.md) · [Verification](Verification.md)

Started on main at 9ee85ba with untracked Archive/AgentInstructions, Blender head and hero work, hero reference and Tests Python cache. No active editor observed. The user authorized a plan followed by implementation of the small expedition campfire. No publication or changes to player saves.

## Work record

The primary completed the plan and reference comparison before implementation. The runtime anchor is at +90 cm while the generated box half-height is 150 cm. The marker needs an independent floor reference. The suggested X link could not be inspected. The plan selects a single animated card.

The procedural objects agent wrote the opaque recipe and buffer tests. The bounded worker located fixtures and extended the opt-in generated Table probe. The primary authored the materials, integrated actor state, added lifecycle coverage and owns builds and closeout. Independent review identified the early restore and probe cleanup risks. The Unreal QA agent owns rendered sessions. Runtime model usage and cost were unavailable.

## Editor and component checks

The initial sandboxed commandlet stalled during SDK discovery. A NullRHI write then rejected material recompilation. The [rendered D3D11 authoring pass](../../../GirlSavior/Saved/SmallCampfire48/Graphs3.log) with `-AllowCommandletRendering -RenderOffscreen` wrote all three assets. A fresh [readback](../../../GirlSavior/Saved/SmallCampfire48/Verify1.log) verified source, pins and settings. Both logs warn about the existing filesystem DDC.

The first Editor build caught const and iterator errors in the new probes and leaked namespace aliases when puzzle sources shared a unity file. Scoped the aliases to their callers. The [rebuilt Editor](../../../GirlSavior/Saved/SmallCampfire48/Editor3.log) passed. The [five focused tests](../../../GirlSavior/Saved/SmallCampfire48/Tests3/Report/index.json) passed without test warnings. Two startup condition messages also occur before test discovery in the Step 47 baseline. Seven seeds yielded 2,124–2,220 triangles with wood and 2,148–2,244 with ash. Ready buffer construction took 0.065–0.128 ms, excluding upload. Heights were 108.39 and 81 cm. [Measurements](../../../GirlSavior/Saved/SmallCampfire48/Tests3/Tests.log)

The actor owns one non-colliding procedural section. Four existing side components and one flame component use planes with no shadows. Heat is primitive data. The existing timer stops on expiry or teardown. The lifecycle test covers a rotated deep ward and restores half-intensity warning and spent before BeginPlay. No new timer, gameplay RNG draw, save field or per-frame CPU simulation was added.

## Rendered checks

The first PIE attempt bypassed the exit from the starting pocket. The fixture now observes Active there first. PIE B completed but shader warmup and the shared screenshot queue invalidated the early images. A duplicate PIE launch C was stopped. Floating PIE D still captured another viewport in three frames. The final Editor probe reads the game viewport through Slate. These are isolated diagnostics with staged movement, suspended enemy attack ticks and an automatic upgrade choice. The Torch-hidden shot is a visibility control. The player normally keeps the Torch.

The [first cooked view](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-SaveSpent-A/Captures/48-BurningB.png) lost the plinth and grain to glare. Reduced surface reflectance, kept the metal lip brighter and gave shadowed stone a weak warm contribution while burning. The [updated authoring log](../../../GirlSavior/Saved/SmallCampfire48/Graphs4.log) contains a separate SM5 engine debug wireframe cross-compile diagnostic. The [fresh graph readback](../../../GirlSavior/Saved/SmallCampfire48/Verify2.log) verified all three assets. Raised and widened the light source within the flame to reduce the black disc cast by the bowl, keeping the same illumination range.

The [final Editor build](../../../GirlSavior/Saved/SmallCampfire48/Editor6.log) produced DLL SHA-256 `2BA782DE8E7843076A14FC9FA3EA16406BDF2BA9836CE152B9090E6E574D399B`. [Floating PIE E](../../../GirlSavior/Saved/SmallCampfire48/QA/PIE-Live-E/Verdict.json) used D3D11, a 1280 × 722 game view, generated Rescue.Liora seed 1 and the 950 cm Torch. The [timeline](../../../GirlSavior/Saved/SmallCampfire48/QA/PIE-Live-E/Game.log) shows ignition at 2.069 s, warning at 24.071 s, expiry at 32.075 s, LightStep, successful exit and re-entry and rejected reuse. The scene averaged 8.50 ms over 3,012 frames. The close hero obscured part of the spent bowl on the immediate PIE retry frame.

[Prepared wood](../../../GirlSavior/Saved/SmallCampfire48/QA/PIE-Live-E/Captures/48-Unlit.png) · [Burning](../../../GirlSavior/Saved/SmallCampfire48/QA/PIE-Live-E/Captures/48-BurningA.png) · [Torch hidden](../../../GirlSavior/Saved/SmallCampfire48/QA/PIE-Live-E/Captures/48-Burning-TorchHidden.png) · [Warning](../../../GirlSavior/Saved/SmallCampfire48/QA/PIE-Live-E/Captures/48-Fading.png)

## Win64 Development

Ran `GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -Phase Full -OutputRoot GirlSavior/Saved/SmallCampfire48/Build4 -CookCacheRoot GirlSavior/Saved/RuntimeExpeditionGeneration/38/DDC` from the repository root. [Build4](../../../GirlSavior/Saved/SmallCampfire48/Build4.stdout) succeeded with one legacy filesystem DDC warning during cook. Inner executable SHA-256 `31813DB09ACEC598A708BC7BD4A61C83AE4470775F822531C70127968F52002B`.

Build2's save probe searched fixed-map neighbor fields. Build3 used the actual module openings and published the adjacent room, but the scripted return from the [restored marker](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-ResumeBurning-B/Timeline.txt) caused a valid first-entry save in the previously skipped hearth room. The corrected probe also crosses back before shutdown. [Reproduction](Verification.md#reproduce-the-rendered-witness)

The [final Automation report](../../../GirlSavior/Saved/SmallCampfire48/Full3/Report/index.json) contains 253 successes, including 20 with warnings, zero failed or unfinished tests. The five hearth tests and authored map catalog passed cleanly. [Log](../../../GirlSavior/Saved/SmallCampfire48/Full3/Tests.log)

### Cooked gameplay and cold Continue

The [Win64 scene](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-SaveSpent-C/Game.log) ran on D3D12, RTX 5080, 1280 × 720, base Torch, Rescue.Liora seed 1. This is the relocated saved Blueprint on a generated 16-room route. The burning source cast a smaller shadow after the height adjustment. The nearby hero can cover part of the ornament. The occluded side is very dark once spent. The assembled mesh used 2,156 triangles with wood and 2,180 with ash. Build and upload calls took 0.458 and 0.735 ms. Mean scene frame time was 3.217 ms over 8,031 frames with attack ticks suspended. This measures the scene on this PC. Incremental GPU time, target cards, full combat, wall leakage and audible warning remain unverified. Loading the old Camp fixture repeated the two prior loot display name errors tracked by [GS-022](../../OpenItems/GS-022-SaveProgressPlaytest.md).

| Before ignition | Burning | Warning | Spent |
| --- | --- | --- | --- |
| [Logs](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-SaveSpent-C/Captures/48-Unlit.png) | [First view](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-SaveSpent-C/Captures/48-BurningA.png) · [Second view](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-SaveSpent-C/Captures/48-BurningB.png) · [Torch hidden](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-SaveSpent-C/Captures/48-Burning-TorchHidden.png) | [Four seconds](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-SaveSpent-C/Captures/48-Fading.png) | [Ash](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-SaveSpent-C/Captures/48-Spent.png) |

Both fixtures reached generation 10 at Rescue.Liora.Hearth.Entry.West. Each matching cold process passed with one Fortress upgrade, held time, the same cosmetic seed and two byte-identical save banks after release and capture.

- [Burning save](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-SaveBurning-C/Timeline.txt) and [Table Continue](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-ResumeBurning-C/Timeline.txt) retained 29.6694 seconds and seed 258190253. [Restored flame](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-ResumeBurning-C/Captures/48-ResumeBurning.png)
- [Spent save](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-SaveSpent-C/Timeline.txt) and [Main Menu Continue](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-ResumeSpent-C/Timeline.txt) retained zero seconds and seed 1668663758. [Restored ash](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-ResumeSpent-C/Captures/48-ResumeSpent.png)

### Runtime-spawned control

The [Gathering run](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-GatheringLive-A/Game.log) exercised Runtime.Campfire.Early spawned on ResourceGathering.Weapon seed 1. The 300 cm half-width ward appeared above the floor despite its extra depth. The nearest corner extends beyond the lower edge of this frame. ClearLight was selected after ignition. Escape, re-entry and rejected reuse passed. [Active](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-GatheringLive-A/Captures/48-BurningB.png) · [Spent](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-GatheringLive-A/Captures/48-Spent.png) · [Verdict](../../../GirlSavior/Saved/SmallCampfire48/QA/Win64-GatheringLive-A/Verdict.json)

## Player acceptance and cleanup

On 14 December 2026 the player accepted step 48 and requested cleanup. The [manual launcher check](../../../GirlSavior/Saved/SmallCampfire48/QA/ManualSmoke-Build4.json) reached the ignition prompt before cleanup. Broader lighting and pressure checks remain with [GS-026](../../OpenItems/GS-026-TorchAndCampfires.md).

Removed the four local builds, cook and staging copies, launcher, caches, temporary directories and Intermediate folders. Verified zero executables, package containers, launchers or Intermediate directories remain. All 36 save files retained their original hashes. Logs, manifests and captures remain available. [Cleanup inventory](../../../GirlSavior/Saved/SmallCampfire48/Cleaned.txt) · [Save hashes](../../../GirlSavior/Saved/SmallCampfire48/RetainedSaveHashes.csv)
