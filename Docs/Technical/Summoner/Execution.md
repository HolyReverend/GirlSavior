# Step 76 · Summoner

19 December 2026 · [Roadmap](../Roadmap/EnemyMechanics.md#step-76) · [Design](../../GameDesign/Mechanics/Enemies/Summoner/README.md) · [Accepted by the player on 19 December 2026](../../OpenItems/GS-039-SummonerPlaytest.md)

## Manual starts (retired)

Former location `GirlSavior/Saved/Step76/Acceptance/Preview`. These Development shortcuts use isolated profiles, Russian, DX11, 1280 × 720, a 120 FPS cap and normal player control. The risk branch from Rescue Liora is available directly. Campaign mission selection and generated room rosters are unchanged.

1. Solo with sound. Watch the disk rise and the segmented ring close. Listen for movement from the entrance.
2. Solo muted. Try one pistol hit during preparation, then retry with four quick hits to interrupt it.
3. Mixed, muted. Let the pair arrive while avoiding the initial Pursuer. Repeat with dash on cooldown and check sight lines to the ritual and the exit.
4. One place left. The ordinary wave may use the last place. The ritual needs two.

The character uses a temporary primitive silhouette. Final modeling and animation remain in Blender production. The sounds reuse stone impacts at different pitches.

## Runtime

The placed caster has 35 HP and walks at 300 cm/s. It seeks a visible position 5–8 m from the hero and prefers cover behind a nearby ally. A 1.5 s opening on the standalone ritual profiles gives the camera and pair time to settle. The shared wave reservation owns both places and the original entrance. The caster stops for 1.2 s without taking the dangerous attack slot. A hit or a shorter range alone leaves preparation intact. The first actual arrival earns the 0.7 s recovery and advances wave time. Cancellation and success both start the 8 s personal cooldown.

## Reproduction

From GirlSavior with the editor closed, build GirlSaviorEditor Win64 Development. The saved assets can be regenerated with [AuthorSummoner76.py](../../../GirlSavior/Tests/AuthorSummoner76.py) using UnrealEditor-Cmd and ExecutePythonScript. Use a fresh package root.

```powershell
python Tests/RunAutomation.py
./Build/PackageGirlSaviorWin64.ps1 -Configuration Development -OutputRoot "$PWD/Saved/Step76/Acceptance"
./Tests/PrepareSummoner76Preview.ps1
./Tests/RunSummoner76QA.ps1 -BuildRoot "$PWD/Saved/Step76/Acceptance"
```

## Evidence

The first placement put the caster at the screen edge and the initial refill took the ordinary path. The second build let the caster reposition before the first refill, leaving only 8 pixels at the ring edge. The acceptance maps place the caster deeper in view. Early probe runs stopped on a storage check before the standalone map had opened a campaign. The runner now checks the isolated directory and valid profile identifier directly.

UE 5.9 Editor and Win64 Development built successfully. All three saved maps were reopened. The full Automation report is `GirlSavior/Saved/AutomationRuns/run-e5y57y5t/Summary.json`. All 339 tests passed, including 25 with warnings. Both startup condition errors match run-ln9b_j08. After normalizing temporary world names, the extra warning key was an empty UnrealCanvasBridge tool list. The cook reported zero errors and zero warnings.

The final nine runs under `GirlSavior/Saved/Step76Evidence/QA` from Success-20261219-121543-791 through Retreat-20261219-121653-605 exited 0 with PASS markers. The runner used muted DX11, 120 FPS and a 950 cm base Torch. The acceptance executable SHA-256 is `3F14D750FB6DFF57A25169E6EC26E6089C1C8E0C4A82A5DEF452F98F279ACB86`. Four shortcut targets and argument strings were read back. The two superseded packages were removed.

| Case | Observation |
| --- | --- |
| Success and Solo | The branch reserved SBank1 at 1.545 s, released two at 2.746 s and committed the next group 5.215 s later. Both entrants crossed the view bounds. Solo also released two. |
| Hit and Kill | A pistol hit left 25 HP during preparation. Four hits cancelled before release with both places free and no wave clock change. |
| Limited | At two living enemies and target three, only ordinary refill used the remaining capacity. |
| Blocked and Room | Occupying a selected slot with a collision box or moving the hero into another room cancelled both places. |
| Partial | The test suppressed the second spawn. One live Pursuer remained, no places stayed reserved and the next arrival followed 5.244 s later. |
| Retreat | Closing to less than 455 cm preserved the ritual and recovery. The caster walked back past 500 cm at 3.720 s. |

The final mixed frames show the segment progression, distinct melee sector, raised disk and cleared ring after cancellation. The first projected bounds crossed the viewport while the bodies were still dark. Two later shots in `ApproachLate-20261219-121707-137` show both summoned Pursuers approaching from below with the initial Pursuer on the upper left. The player confirmed that the mechanic works and accepted Step 76.

## Cleanup

Verified the executable hash before removing the entire GirlSavior/Saved/Step76 tree, including cook, staging, archive, shortcuts, four manual profiles and ten QA profiles. Verified the tree was absent. Logs and captures remain under GirlSavior/Saved/Step76Evidence. The Automation report and reusable fixtures are retained.
