# Step 25 execution record

Historical execution record for the comparison builds. Historical output paths identify the original local files. [Player verdict and current baseline](../../../Docs/Technical/LightingBaseline.md#player-verdict) · [Retained material](../../LightingComparison/README.md)

## 2026-12-09 · Starting point

Revision `b3d5250` on `main`. The worktree already contains modified project instructions, artwork documentation, the mechanics checklist and GS-043, with untracked art and asset work. The user authorized the technical plan and its step-by-step implementation in the project workspace. Place comparison output under `GirlSavior/Saved/LightingComparison/` with distinct profiles, logs, builds and traces.

| Pass | State | Evidence |
| --- | --- | --- |
| 25A | Verified | Four isolated viewport launches supplied active setting readback. |
| 25B | Verified for the tested lifecycle | Unreal saved the projection material. Editor and Win64 built. Torch and hearth ran in the comparison package. |
| 25C | Partially verified | 1440p views, three local timing windows and the hearth lifecycle have evidence. Opaque containment, motion and dense combat still need their own checks. |
| 25D | Open | Control hardware measurements, final rendering selection and player verdict required. |

## Native and asset checks

- The pre-implementation case reached the `TorchFillLifecycle` assertion and failed to find a fill. Its fixture also logged missing setup. The corrected fixture requires a bound hero before testing the fill. Initial result (historical output `GirlSavior/Saved/LightingComparison/TorchTestRed/Report/index.json`)
- The material authoring commandlet ran with DX12 and `-AllowCommandletRendering`. It saved the asset under `Art/Materials/Expeditions/LightingComparison` and reported `STEP 25 LIGHT FUNCTION READY`. Authoring log (historical output `GirlSavior/Saved/LightingComparison/AuthorMaterial02.log`)
- The core lighting change passed `GirlSavior.` with 236 completed, zero failed, 11 warning-bearing passes and exit 0. `GirlSavior.Expeditions` with Local Fill and Extended Torch passed 62 cases, zero failed, four warning-bearing passes and exit 0. The suite checks candidate creation, light attachment, unpossession cleanup and Clear Light radius propagation. These runs precede the Camp preview addition. Full core report (historical output `GirlSavior/Saved/LightingComparison/Automation/Report/index.json`) · Flagged report (historical output `GirlSavior/Saved/LightingComparison/AutomationFillExtended/Report/index.json`)
- The Editor build with the Camp preview also succeeded. `GirlSavior.` completed 236 cases with zero failed, 14 warning-bearing passes and exit 0. Final editor build (historical output `GirlSavior/Saved/LightingComparison/EditorCampPreviewBuildConsole.log`) · Final full report (historical output `GirlSavior/Saved/LightingComparison/AutomationFinal/Report/index.json`)
- Review caught a separate checkpoint assignment to the key light. Attachment, the live upgrade, restore and reset now route through `SetExpeditionTorchRadius`. The visual companion and key share one update even when the checkpoint applies a card after the pawn binds.

## Win64 package

The final Development package was rebuilt with the Camp preview and staged from the completed `Pkg25B` cook. The cook and the staging inventory contain `ExpeditionRoomConnections` and `M_LocalLightFill`. Win64 build, stage and archive exited 0. The executable hash is `A91A62208E4220ECC03530DF489D6DE2E8CD32ADD82AEB763782891FD3A7A887`. Build log (historical output `GirlSavior/Saved/LightingComparison/Pkg25Final/BuildConsole.log`) · Stage log (historical output `GirlSavior/Saved/LightingComparison/Pkg25Final/CookConsole.log`) · Package inventory (historical output `GirlSavior/Saved/LightingComparison/Pkg25Final/ToolLogs/FinalCopyWin64_UFSFiles.txt`)

The first cook command lost the closing quote of its final user-directory override. Appending a separate cooker flag preserved the argument boundary. The second cook completed. AutomationTool then required write access to the installed engine's `Intermediate/Build/BuildCookRun/StagedBuild_GirlSavior.ini`. Stage and archive used the existing cooked output and the allowed engine-intermediate write.

## Rendered 1440p comparison

All four Door launches used the same Win64 Development executable and Base Torch. The closed and open gate view checks reported 2560 × 1440 and identical screen-centered hero projection. Startup readback separated the profiles, and the Local Fill run created the projected 950 cm source. The existing warning sidestep assertion failed in all four launches, including Saved. The native marker reported failure even though the game process exited 0. Treat the captured warning stills as visual observations. The location, cooldown and damage checks remain open. QA notes (historical output `GirlSavior/Saved/LightingComparison/QaVerification.md`)

| Profile | Observation from the gate and warning stills | Evidence |
| --- | --- | --- |
| Saved | Brightest near the gate. The white highlight flattens tile and jamb detail. | Run (historical output `GirlSavior/Saved/LightingComparison/QaDoorSaved/Run.log`) |
| Direct | Clearer near tiles and deepest shadow on the side of the hero facing the camera. | Run (historical output `GirlSavior/Saved/LightingComparison/QaDoorDirect/Run.log`) |
| Lumen Lite | Indirect light recovers side and jamb detail with a cooler tone. | Run (historical output `GirlSavior/Saved/LightingComparison/QaDoorLumenLite/Run.log`) |
| Local Fill | Similar floor to Direct at this pose with warmer gradation on the hero. | Run (historical output `GirlSavior/Saved/LightingComparison/QaDoorLocalFill/Run.log`) |

The saved gate's camera fade intentionally makes the closed foreground panel translucent. The cyan threshold cue still distinguishes the door states. Verify the hidden side with an opaque gate, a comparable camera and a marked control target. All four Pursuer warnings read in grayscale stills, with some contour hidden by the hero or jamb. A movement recording and a Shooter warning in active hearth overlap are still required. Gate frames (historical output `GirlSavior/Saved/LightingComparison/QaComparison-ClosedGateA2.png`) · Grayscale warnings (historical output `GirlSavior/Saved/LightingComparison/QaComparison-A2WarningGrayscale.png`)

### Small hearth and Camp

Direct, Lumen Lite and Local Fill completed the saved Camp Table and Liora hearth route. The Local Fill run selected Clear Light with the Extended Torch after an 8.000-second offer wait. Radius on the gameplay source went from 1250 to 1350 cm. Ignition was at 0.504 game seconds, fading at 22.504 and expiry at 30.504. The ward expired on schedule, the preview source was already lit on return to Camp and a fresh expedition had an unlit hearth. Direct (historical output `GirlSavior/Saved/LightingComparison/QaHearthDirectBasic/Run.log`) · Lumen Lite (historical output `GirlSavior/Saved/LightingComparison/QaHearthLumenLiteBasic/Run.log`) · Local Fill and Clear Light (historical output `GirlSavior/Saved/LightingComparison/QaHearthFillClear8/Run.log`)

A second Local Fill run took Clear Light immediately and verified the same 1250 → 1350 cm change. The measured game-clock burn was 30.001 seconds, compared with 30.000 seconds after the eight-second choice. Both returned through early extraction and found a fresh unlit hearth in the next run. Immediate choice (historical output `GirlSavior/Saved/LightingComparison/QaHearthFillClear0/Run.log`)

The initial burning shot includes the card offer. The post-choice shot is the clean burning control for the Clear Light run. The basic Direct and Lite runs selected different cards, so use them as phase evidence. The first transition-frame spent screenshot retained the HUD's previous one-second warning while the visible ward was gone. Sample settled phases as well. The native route was quiet. Early Camp arrival and a lit return were observed. Testing the hearth edge under live fire remains open. Clear Light frame (historical output `GirlSavior/Saved/LightingComparison/QaHearthFillClear8/CampfireClearLight.png`) · Spent transition (historical output `GirlSavior/Saved/LightingComparison/QaHearthFillClear8/CampfireSpent.png`)

The newer Local Fill run added two delayed captures and passed with exit 0. Mid-fade shows the countdown and cyan ward. After the settled spent delay, the ward has gone, the Torch still lights the floor and the HUD reads «Костёр погас». The hero overlaps the placeholder hearth in this viewpoint. Mid-fade (historical output `GirlSavior/Saved/LightingComparison/QaHearthSettled/CampfireMidFade.png`) · Settled spent frame (historical output `GirlSavior/Saved/LightingComparison/QaHearthSettled/CampfireSettledSpent.png`) · Result (historical output `GirlSavior/Saved/LightingComparison/QaHearthSettled/Result.json`)

A rendered Local Fill PIE witness exercised the saved Camp station with scripted near and far placement of the local pawn. The fixed key rose from 0 to 1800 lm over the approach, with 23 intermediate samples. Its attached fill rose from 0 to 360 lm. Both stayed at the same world location after the pawn moved away. The process exited 0 and the saved map fingerprint matched. The existing flame and warm ground patch are visible in the before frame. The after frame verifies a brighter preview pool. The intended dark-to-lit player presentation still needs the Camp art and normal first-visit check. PIE result (historical output `GirlSavior/Saved/LightingComparison/QaCampPreviewPIE/FillVerified/ProcessResult.json`) · Before (historical output `GirlSavior/Saved/LightingComparison/QaCampPreviewPIE/FillVerified/CampBefore.png`) · After (historical output `GirlSavior/Saved/LightingComparison/QaCampPreviewPIE/FillVerified/CampAfter.png`)

## Local frame-time measurements

`Pkg25Measured` adds the timing and settled-phase witnesses. Its executable SHA-256 is `788F5B2C18A9F67FBD873259099E7FF32E80290C6F130E7B4BDD44EE6E9815B4`. Serial DX12 runs used the same closed gate pose, native 2560 × 1440 at 100%, fixed adaptation, Base Torch, VSync and frame cap disabled. Each candidate captured about 60.5 seconds after warmup without screenshot requests. This machine is an RTX 5080 with a Ryzen 7 9700X. Package log (historical output `GirlSavior/Saved/LightingComparison/Pkg25Measured/CookConsole.log`)

| Profile | Frames | Mean FPS | 1% low FPS | Frame p95 / p99, ms | GPU p95, ms | Frames above 25 ms | Longest, ms | Evidence |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| Direct | 13734 | 227.0 | 157.2 | 5.273 / 5.628 | 3.842 | 0 | 12.730 | [Result](../../LightingComparison/Evidence/Runs/Timing25Direct/Result.json) · [Metrics](../../LightingComparison/Evidence/Runs/Timing25Direct/FrameSummary.json) |
| Lumen Lite | 13243 | 218.8 | 137.0 | 5.618 / 6.200 | 3.872 | 1 | 25.131 | [Result](../../LightingComparison/Evidence/Runs/Timing25LumenLite/Result.json) · [Metrics](../../LightingComparison/Evidence/Runs/Timing25LumenLite/FrameSummary.json) |
| Local Fill | 11616 | 192.0 | 133.7 | 6.188 / 6.547 | 4.673 | 0 | 14.448 | [Result](../../LightingComparison/Evidence/Runs/Timing25LocalFill/Result.json) · [Metrics](../../LightingComparison/Evidence/Runs/Timing25LocalFill/FrameSummary.json) |

Direct had the lowest p95 in this stationary view. Lumen Lite added jamb detail with a frame p95 0.345 ms above Direct. Local Fill warmed the hero with a frame p95 0.915 ms above Direct. All three met the frame-only thresholds for this local window. These local measurements preceded the player verdict. Target-hardware budget verification still requires repeat runs, dense gameplay, transition timings, GPU pass attribution and memory readings.

## Required skills

- `stage-orchestrator` for execution state and evidence.
- `verification-before-completion` for fresh logs and accurate delivery status.

## RTX 5080 continuation

### Door regression

Two DX12 Direct runs of the same packaged build compared the timed warning with and without a screenshot request. With the screenshot, the sampled game frame jumped to 308 ms across the 300 ms locked warning. The hero was clear by recovery with health and barrier intact, but the probe never sampled the clearance during the preparation phase. With no capture on that frame, the hero cleared the warning during preparation and reached recovery grounded, unprotected by a dash and with 46 ms of dash cooldown left. The fix removes the screenshot from the timed sidestep. The rendered door regression still records its static gate frames. [Failure trace](../../LightingComparison/Evidence/Runs/DoorTraceWithCapture/Run.log) · [Control trace](../../LightingComparison/Evidence/Runs/DoorTraceNoCapture/Run.log) · Fixed Direct run (historical output `GirlSavior/Saved/LightingComparison/Door25FixedDirect/Result.json`)

### Opaque door and dash

The Development comparison uses the same authored map with an opaque shadow-casting gate, an unlit far-side witness and the normal gameplay camera. In all three 1280 × 720 profiles the same pixel region over the witness was black with the door closed. After opening it averaged 184.13, 186.47 and 192.76 on an 8-bit display brightness scale for Direct, Lumen Lite and Local Fill respectively. The closed gate intersected the Torch-to-witness segment. The open gate cleared it. Each dash crossed world Y 400 on capture frame 22 while the movement component reported an active dash. [Closed comparison](../../LightingComparison/Evidence/Screenshots/01-Closed-door.png) · [Open comparison](../../LightingComparison/Evidence/Screenshots/02-Open-door.png) · [Threshold comparison](../../LightingComparison/Evidence/Screenshots/03-Dash-threshold.png)

A stricter repeat validated all 50 consecutive simulation frames, the same control point, and the same threshold crossing in each profile. The Direct regression also retained the static gate screenshots after the timed sidestep fix. [Direct room](../../LightingComparison/Evidence/Runs/Room25FinalDirect/Result.json) · [Lumen Lite room](../../LightingComparison/Evidence/Runs/Room25FinalLumenLite/Result.json) · [Direct regression](../../LightingComparison/Evidence/Runs/Door25FinalDirect/Result.json) · [Local Fill room](../../LightingComparison/Evidence/Runs/Room25FinalLocalFill/Result.json)

The clips contain 50 frames at 30 FPS. [Direct](../../LightingComparison/Evidence/Video/Dash-Direct.mp4) · [Lumen Lite](../../LightingComparison/Evidence/Video/Dash-LumenLite.mp4) · [Local Fill](../../LightingComparison/Evidence/Video/Dash-LocalFill.mp4)

### Shooter in Torch and hearth overlap

The saved Camp Table starts the Liora route and lights the hearth at the early exit. The staged Shooter uses the cooked Blueprint and standard encounter registration. The hero walks outside the ward into the overlap of the two visible light sources, a red targeting line shows the locked warning, the Shooter fires, and the hero returns inside the ward at full health. The probe checks the exposed floor against both attenuation radii and matches the projectile to the presented warning by attack ID. The earlier unregistered setup fired a projectile without drawing the warning and is excluded from the comparison. [Direct log](../../LightingComparison/Evidence/Runs/Fight25PresentedDirect/Run.log) · [Lumen Lite log](../../LightingComparison/Evidence/Runs/Fight25PresentedLumenLite/Run.log) · [Local Fill log](../../LightingComparison/Evidence/Runs/Fight25PresentedLocalFill/Run.log)

The recordings use 75 consecutive frames at 30 FPS from Win64 Development `Pkg25RTX5080Final`, executable SHA-256 `73CBBD1ADC83E206D591F9D1EABC7B4FF1AA423DE178279DDC760FE064A30802`. Every profile shows the warning on frame 34 and fires on frame 45. The ordinary random hearth choices shifted the approach position by up to 13.7 cm at frame 30 and gave Local Fill 103 instead of 100 maximum health. Use these takes to compare warning and projectile visibility at the same attack phase. Use the fixed gate for pixel-matched lighting. [Warning comparison](../../LightingComparison/Evidence/Screenshots/04-Shooter-warning.png) · [Shot comparison](../../LightingComparison/Evidence/Screenshots/05-Shooter-shot.png) · [Direct video](../../LightingComparison/Evidence/Video/Overlap-Direct.mp4) · [Lumen Lite video](../../LightingComparison/Evidence/Video/Overlap-LumenLite.mp4) · [Local Fill video](../../LightingComparison/Evidence/Video/Overlap-LocalFill.mp4)

### Interactive comparison

Three Windows shortcuts open the same room in 2560 × 1440 at the same starting position with the Base Torch and fixed exposure. Each has isolated user settings. Their stored targets and arguments launched the three profiles and reported the same opaque gate and start position. Press G beside the door to toggle it, use WASD to move and press Left Shift to dash. Windows shortcuts (historical output `GirlSavior/Saved/LightingComparison/CompareProfiles`) · Launch checks (historical output `GirlSavior/Saved/LightingComparison/ReviewRTX5080/ShortcutSmoke.json`)

These RTX 5080 diagnostics supported the comparison. The player chose Lumen Lite on 2026-12-09. The RTX 4060 and RX 6600 performance checks remain open. [Comparison set](../../LightingComparison/README.md)
