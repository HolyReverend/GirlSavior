# Step 77 · Burrower

19 December 2026 · [Roadmap](../Roadmap/EnemyMechanics.md#step-77) · [Design](../../GameDesign/Mechanics/Enemies/Burrower/README.md) · Accepted by the player on 19 December 2026

## Manual starts (retired)

Former location `GirlSavior/Saved/Step77/Playtest/Preview`. The four Win64 Development shortcuts have separate profiles, Russian text, DX11, 1280 × 720 and a local 120 FPS cap. Starts 01 and 02 use open floor in the Rescue Liora risk branch. Starts 03 and 04 add a Pursuer. Muted starts 02 and 04 put dash on cooldown for six seconds at the first warning.

Walk around the crack, then step out of the separate swipe sector. On another attempt stand on the marked center or change rooms during the warning. The crack should disappear. The next eligible check can mark a new point. Shoot during the rise to check vulnerability. Repeat with the Pursuer present.

## Scope

The room profile opts in with a single Burrower recipe. The encounter checks ordinary refill limits and reserves one place for one second on visible open floor 2–4 m away. A successful spawn starts the shared interval. Cancellation preserves the last actual arrival. The body has 30 HP and waits 0.30 s before pursuing at 320 cm/s with the existing Pursuer swipe. The shell and paws are temporary primitives pending Blender work.

As in Step 76 the new starts are standalone. Campaign rosters, finite entrance recipes and saved layouts remain unchanged. The mixed test uses a living Pursuer. Simultaneous visibility with a Summoner ritual remains outside these starts because both use the same pending wave reservation.

## Reproduction

From GirlSavior, build GirlSaviorEditor Win64 Development with UE 5.9. Regenerate the saved assets with UnrealEditor-Cmd and [AuthorBurrower77.py](../../../GirlSavior/Tests/AuthorBurrower77.py) via ExecutePythonScript. Use a fresh package root.

```powershell
python Tests/RunAutomation.py
./Build/PackageGirlSaviorWin64.ps1 -Configuration Development -OutputRoot "$PWD/Saved/Step77/Playtest"
./Tests/PrepareBurrower77Preview.ps1
./Tests/RunBurrower77QA.ps1 -BuildRoot "$PWD/Saved/Step77/Playtest"
```

## Verification notes

The first packaged Solo attempt lost the warning 0.16 s into a lateral walk. The site was close to foreground geometry and used the larger Summoner visibility test. The selector now prefers the horizontal camera axis and checks the crack at floor level. The same walk passed in Editor game mode and Win64. The original combined rejection reason did not isolate which sample was lost. Keep a moving-camera check alongside static visibility checks.

The second package passed all six scenarios but its Solo frame showed a ready dash during a measured cooldown. Restoring a cooldown while walking does not change movement mode, so the HUD's cached deadline stayed stale. The HUD now queries the movement component when refreshing its readout. Verify the countdown in a rendered frame whenever a fixture restores movement state without moving the pawn.

The editor runner saw another project's running editor. GirlSavior ran separately with UnrealEditor-Cmd, NullRHI and the full GirlSavior. filter, using RunAutomation.py --inspect for the exit status, report and log. Overlapping editor processes also collided on the default MCP port. The repeat used -ModelContextProtocolPort=18177.

## Playtest build

Editor and Win64 Development built successfully. Both maps were reopened and the cook reported zero errors and warnings. The executable SHA-256 is `D60C1D579C707E586485DDA7BC5D466EDAAFD7E24154FFEDF3386C0F1F6F2C8B`. The four shortcut targets and arguments were read back. A separate offscreen run of the fourth launch configuration with a fresh QA directory and Mixed probe confirmed the six-second cooldown and 120 FPS setting.

All 339 tests passed, including 25 with warnings. See `GirlSavior/Saved/AutomationRuns/inspect-_fy2c191/Summary.json`. Both startup condition errors match Step 76. The extra warning concerned an empty UnrealCanvasBridge tool list.

Packaged logs and frames are under `GirlSavior/Saved/Step77Evidence/PlaytestQA`. Solo walked 140 cm during the 1.007 s warning at 3 m, retained 100 HP and escaped the 0.600 s sector. The swipe began 0.565 s after arrival. The frame shows 4.3 s of dash cooldown. Mixed added one Burrower beside the Pursuer. Room and Blocked cleared the warning and reservation. Cadence killed the vulnerable body 0.125 s into the rise, blocked the second mark after 5 s and measured 6.258 s between actual arrivals. The shell can look overexposed near the base Torch.

One Occupy launch crashed in navigation before the planned teleport. Five fresh profiles on the same executable then passed Occupy with exit 0, no live body, no warning, no reservation and unchanged wave time. The crash remains unresolved in [GS-046](../../OpenItems/GS-046-NavigationStartupCrash.md).

## Acceptance and cleanup

The player confirmed correct behavior and accepted Step 77. Verified the executable hash and removed Saved/Step77, including all build outputs, shortcuts and isolated manual and QA profiles. Verified the directory was absent. Logs, captures and the GS-046 crash dump remain in Saved/Step77Evidence.
