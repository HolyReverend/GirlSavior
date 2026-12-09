# Step 25 verification protocol

Historical record of the Step 25 comparison. Procedures and settings below describe the experiment. Historical output paths identify the original local files. [Accepted baseline](../../../Docs/Technical/LightingBaseline.md) · [Retained material](../../LightingComparison/README.md)

## Scenario contract

| Scenario | Entry | Match between runs | Accept when |
| --- | --- | --- | --- |
| `Door` | `/Game/Maps/TestMaps/ExpeditionRoomConnections` via the Development fixture | Same hero and camera pose by the shared gate, then open and dash through the arch. Capture the far side, nearby crate or column and a control point beyond the Torch. Repeat Base and Extended. | Near tile detail and contact stay readable. The closed gate and wall hide the control. The open gate reveals only the reachable portion. The exposed edge tracks the dash. |
| `LightingRoom` | `/Game/Maps/TestMaps/ExpeditionRoomConnections` in an isolated Development process | Same Base Torch, opaque gate, matte witness, hero and camera. Open with mapped G and dash through the middle. Manual mode leaves the room at the same starting pose. | Closed geometry contains the source-to-witness ray and the target stays dark. The open target receives light. Mapped Shift crosses the open threshold and produces 50 numbered frames at 30 Hz. |
| `OpaqueDoor` | `/Game/Maps/TestMaps/CombatPrototypeRoute` via `-Manual` | Use the Step 8A control pose 700 cm from the route door. Mark the far floor and a control subject. Capture both states with the same camera and without foreground transparency. [Original setup](../../../Docs/Technical/TorchAndCampfires/Torch.md#8a-execution-record--2026-12-01) | The closed geometry contains Torch and fill. Opening reveals only the expected volume. |
| `Campfire` | `/Game/Maps/TestMaps/CampPrototype` and `-GirlSaviorRescueProbe=Campfire` for the authored Liora route | Fresh Table launch, ignition with the same starting conditions, both sides of the ward, fading, spent, early return and repeat. Use a Clear Light choice through the existing campfire upgrade flow and pair short and long pick durations. | Light overlaps without clipping the warning or walkable escape. The ward matches the actual protection phase and survives the card selection pause. Only the Torch remains after the hearth fades. Resumed or fresh runs recreate the expected visual state. |
| `Camp` | Main Menu New Game and normal expedition return, with `-Manual -CampPreview` | Compare first ignition preview and ordinary return. Walk from the landing to the Campfire, Table and Workshop. | Fire is a warm local landmark. Routes and actors read. The boundary of the starter area stays dark. The return is already illuminated. |
| `Combat` | Table launch into the saved Liora route and its known ordinary control | Reproduce an attack warning at the Torch edge, projectile, support and an open retreat, with overlapping hearth light where it is present in the route. Record fixture limitations for heavier compositions. | Warning and retreat are readable with sound muted and without relying on warning color. Hidden actors are revealed only by the allowed light or their own cues. |

For `Campfire`, `-ClearLight` requires that the normal offer contains the card and emits a separate post-choice capture and the measured Torch radii. Use a new isolated label if the offer omits it. Compare `-CampfireChoiceDelaySeconds 0` and `-CampfireChoiceDelaySeconds 8`. The existing probe checks the full game-time burn in both cases. Pair runs with the same card. Add `-SettledHearthCaptures` to sample mid-fade and the settled spent frame as well as the transition frames.

## Measurements and selection

Follow the [capture protocol](../../../Docs/Technical/GraphicsPerformanceAcceptance.md#capture-protocol). First capture clean frames and motion. For timings, capture without screenshots during the measured segment. Use fresh processes and isolated settings. Pair all profiles at native 2560 × 1440 Maximum on the RTX 4060 primary PC and 1920 × 1080 Low on the RX 6600 PC. Take three cold and three warm runs, with 60-second warm windows and separate markers for short controllable transitions. Retain the initial hardware and cache facts, frame intervals, CPU/GPU timings, pass attribution, RAM/VRAM, screenshot or video and route notes.

Apply the project p95 15.0 ms and p99 16.67 ms frame thresholds, 60 FPS mean, 50 FPS 1% low and the remaining project limits. Direct light, shadows, indirect or fill, and reflections have a combined GPU budget of 6.05 ms. Reject any disclosure behind a closed gate or unreadable warning or exit. For qualified candidates, prefer the clearest visible result, then the lower critical-path cost if the results are equivalent. Local hardware runs provide diagnostics unless the machine matches the prescribed tier. [Frame checks](../../../Docs/Technical/GraphicsPerformanceAcceptance.md#frame-checks) · [Hardware and limits](../../../Docs/GameDesign/ArtAndPerformance/PerformanceBudget.md)

Keep the engineer's rendered results and the player's verdict in [the execution record](Verification.md). Retain launcher inputs, logs and captures. Apply the [test build cleanup rule](../../../Docs/Technical/ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance) after acceptance.

## Win64 commands

Use PowerShell 7 from the repository root. The build script keeps the existing cook list and adds the room fixture and projection material to this package. The launcher writes isolated user settings and refuses to overwrite a run label.

```powershell
$game = & ./GirlSavior/Tests/BuildLightingComparison.ps1 -Label Package25
& ./GirlSavior/Tests/InvokeLightingComparison.ps1 -Executable $game -Profile Saved -Scenario Door -Label DoorSaved
& ./GirlSavior/Tests/InvokeLightingComparison.ps1 -Executable $game -Profile Direct -Scenario Door -Label DoorDirect
& ./GirlSavior/Tests/InvokeLightingComparison.ps1 -Executable $game -Profile LumenLite -Scenario Door -Label DoorLite
& ./GirlSavior/Tests/InvokeLightingComparison.ps1 -Executable $game -Profile LocalFill -Scenario Door -Label DoorFill
& ./GirlSavior/Tests/InvokeLightingComparison.ps1 -Executable $game -Profile LocalFill -Scenario Campfire -Label HearthFill -Torch Extended -ClearLight -CampfireChoiceDelaySeconds 8
```

The automatic Door run needs `12D ROOMS RESULT PASS` in `Run.log` and the static `ClosedGateA2.png` and `OpenGateA2.png` images. The sidestep window runs without screenshot work. The automatic Campfire run needs `LIORA RESCUE RESULT PASS`, the `CampfireBurning.png`, `CampfireFading.png` and `CampfireSpent.png` images and, with `-ClearLight`, `CampfireClearLight.png` plus the radius readback. Inspect each image and verify the startup CVar readback. Use `-Manual` for recording player-controlled movement in Camp, combat or across the arch. The native Door probe is available in packaged Development.

For frame timing, start `CsvProfile Start` once the player is in the marked scene and issue `CsvProfile Stop` after the marked interval. Unreal writes the CSV under that launch's `User/Saved/Profiling/CSV`. Use a separate capture run for stills and video. Supply inclusive, 1-based data frame bounds when a file contains actions outside the measured interval.

```powershell
python GirlSavior/Tests/SummarizeLightingFrames25.py <capture.csv> --start-frame 1 --end-frame 4800
```

The script reports frame-window statistics and frame-only thresholds. A short transition window reports the overrun count without a per-minute verdict. Use Unreal Insights or GPU profiling for the individual work budgets, memory and trace attribution. [Frame checks](../../../Docs/Technical/GraphicsPerformanceAcceptance.md#frame-checks)

For a repeatable local diagnostic, add `-DiagnosticTiming` to the automatic Door run. The native fixture reaches the closed gate, verifies the same camera and viewport checks, waits two seconds and captures at least 60 seconds with no screenshot requests. The output is `DoorFrameTimes.csv`. Run this mode in separate processes for all three candidates. Capture combat and streaming peaks in separate gameplay runs.

## Required skills

- `girlsavior-art-direction-and-readability` for paired observations and usability criteria.
- `ue-run-tests` and `ue-pie-python` for Automation and scripted gameplay-camera evidence.
- `ue5-performance-packaging` for timing, packaging and active profile readback.

## RTX 5080 continuation

1. Reproduce the door sidestep failure with the same build and without its warning screenshot. Trace dash readiness, the capsule at commit, and any damage. Preserve the 12D gameplay checks when correcting the fixture.
2. Use the same `ExpeditionRoomConnections` map for each playable comparison. Give the fixture gate an opaque shadow-casting surface and add a passive target behind it. Keep the pawn, camera and source fixed for the closed and open pair. Use the real gate input and record the dash through the clear opening.
3. Use the saved Liora hearth and the Base Torch for the overlap recording. Register the staged Shooter through the encounter so the normal feedback presenter receives its warning. Check one active warning, a projectile with the same attack ID, the hero's floor inside both light volumes outside the ward, and the retreat to safety. Inspect the visible warning in the output as well as the run marker.
4. Compare the three profiles using matched stills and the same recording cadence. Supply Windows shortcuts for the shared playable room in Direct, Lumen Lite and Local Fill. Use separate disposable settings for each shortcut.

```powershell
$game = 'GirlSavior/Saved/LightingComparison/Pkg25RTX5080Final/Package/Windows/GirlSavior/Binaries/Win64/GirlSavior.exe'
foreach ($renderer in 'Direct', 'LumenLite', 'LocalFill') {
    & ./GirlSavior/Tests/InvokeLightingComparison.ps1 -Executable $game -Profile $renderer -Scenario LightingRoom -Label "ReviewRoom$renderer" -Capture720p
    & ./GirlSavior/Tests/InvokeLightingComparison.ps1 -Executable $game -Profile $renderer -Scenario Campfire -Label "ReviewFight$renderer" -CombatCapture -Capture720p
}
& ./GirlSavior/Tests/NewLightingRoomShortcuts25.ps1 -Executable $game
```

Use the [archived media exporter](../../LightingComparison/Legacy/Tests/ExportLightingComparisonMedia25.ps1) with `DashFrame` or `OverlapFrame` and 30 FPS. Its comparison mode labels and combines three matching PNGs. In the interactive room use WASD, **G** for the door and **Left Shift** for the dash.

