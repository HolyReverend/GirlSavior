# Step 75 · Shieldbearer

2026-12-19 · [Roadmap](../Roadmap/EnemyMechanics.md#step-75) · [Design](../../GameDesign/Mechanics/Enemies/Shieldbearer/README.md) · [Accepted by the player on 19 December 2026](../../OpenItems/GS-038-ShieldbearerPlaytest.md)

## Acceptance starts (retired)

The four shortcuts in `GirlSavior/Saved/Step75/Final/Preview` used isolated storage, 1280 × 720, DX11, Russian, and a 120 FPS cap. They start ordinary interactive play without the automated driver. Slot 1 is the starter pistol, 2 the shotgun and 3 the rifle.

1. Solo with sound. Leave the safe pocket and approach the shield. Listen for a short knock on a frontal block.
2. Solo muted. Compare the bright chip on the rim with a body hit. Circle the guard, step out of the warned sector and shoot before the shield comes back.
3. Muted pair. The Resource Gathering risk branch starts with two placed enemies and room to retreat.
4. Reinforcements. The Liora rescue risk branch reserves the pair offscreen and admits both through the normal wave system.

These are standalone Development encounters. They do not change Table mission selection, campaign progress or the default enemy pool. The [authoring script](../../../GirlSavior/Tests/AuthorShieldbearer75.py) derives the maps from saved combat and expedition layouts. Only the opt-in wave map binds the two new profiles. The solo wave introduction allows a single Shieldbearer before the usual repeat composition. The separate solo map has no reinforcements.

## Combat

The new Blueprint references an editable definition with 40 HP, 280 cm/s speed and a 60° half-angle. The existing swipe supplies the 170 cm reach, 90° sector, 0.60 s windup, 0.30 s lock, 10 damage and 0.75 s recovery. The [guard](../../GameDesign/Mechanics/Enemies/Shieldbearer/FrontGuard.md) projects each incoming direction onto the floor and includes both edges. Bullets and pellets use reverse travel, turret hits use the vector from impact to turret. A physical block consumes the shot without a damage event. Shot group IDs merge only matching block cues on one enemy. Magic and area damage bypass the guard.

A noncolliding primitive rig inherits body pose, hit reactions and retirement. The first cooked pass washed out the shield because the default primitive material ignored the tint parameter. The rig now uses the combat material's BaseTint. The pose updates after the attack component. Final character modeling remains in the Blender stage.

During the initial solo walk, retreating to the protected pocket after a miss discarded recovery because the shared engagement check cancelled every phase. Keep the end time of an already committed swipe when losing the target. Test both a cancelled preparation and a completed swing with engagement lost. The shield now returns only after the recovery deadline. Death and encounter shutdown still stop the actor.

## Reproduction and cleanup

Run from GirlSavior with the Editor closed.

```powershell
python Tests/RunAutomation.py
./Build/PackageGirlSaviorWin64.ps1 -Configuration Development -OutputRoot "$PWD/Saved/Step75/Final"
./Tests/PrepareShieldbearer75Preview.ps1
```

Packaging needs a fresh output root. Pass the same path to the preview script as -BuildRoot when changing it. The optional Development command `GirlSavior.TestShieldbearer` drives movement, dash and the authored pistol on the three maps. Its four shots target approach, windup, recovery and returned guard. It runs only when requested. The [fixture lessons](../Lessons/FixturesAndEvidence.md#choosing-fixtures-and-reading-test-results) cover Game target placement and isolated engine worlds.

After player acceptance, the Step75 build tree, shortcuts, isolated profiles, 15 QA user directories and temporary authoring scripts were removed. Verified the build and user directories were absent. Logs and 21 selected frames remain under `GirlSavior/Saved/Step75Evidence`.

## Technical verification

Editor and Win64 Development built on UE 5.9. The full Automation report is `GirlSavior/Saved/AutomationRuns/run-ln9b_j08/Summary.json`. All 338 passed, 25 with warnings. Compared with run-x2ueagb3, the extra warning keys reflect changed temporary world numbers and one empty UnrealCanvasBridge tool list. Two startup condition messages match the baseline. The Editor build also reported a Fab plugin dependency warning. No Shieldbearer assertion failed. The initial isolated projectile test did not move reliably in a manually stepped world. It now registers a world context and uses the same range-ending collision sweep as the existing weapon tests.

`GirlSavior.Enemies.Shieldbearer.Combat` covers both inclusive edges, a pellet at 60.1°, rear hits, magic, area, Static Trace with a positive control, restored windup, cancellation and restored recovery without a target. `GirlSavior.Support.OffensiveActives` fires the actual turret at a guarded enemy with an installed barrier. The front round consumes a shot with no loss and the side round removes six barrier points.

Packaged evidence is under `GirlSavior/Saved/Step75Evidence/QA`. Solo-20261219-102057-813 and Branch-20261219-102110-449 ran muted with a 950 cm Torch and verified 120 FPS limit. The pistol left 40 HP on approach, reduced it to 30 during windup and 20 during recovery, then left 20 after the shield returned. The first swing missed after a walking retreat. Shield return followed the first swing by 0.805 and 0.788 s respectively at captured frame boundaries. The mixed wave run Waves-20261219-102120-396 also passed combat checks but a foreground wall partially covered the first warning. Only the wave map start moved toward room centre for the final cook. See `AcceptanceCaptures` for the solo and placed pair.

The player confirmed that the mechanic works and accepted Step 75. The character remains a blockout for later Blender production.

The final Win64 executable SHA-256 is `2E63365AD44D0D099D163871A143BC8CA006A767A9CC2064EB746A47384A6E47`. The executable and both cooked Solo and Branch map files match the preceding run byte for byte. The recentered wave map was reopened and verified in the final package. In Waves-20261219-102242-145 the first sector cleared the wall and the Pursuer stood in the firing lane. In Waves-20261219-102321-544 lateral movement opened a line to the body during recovery. Health went from 40 to 30 and stayed at 30 after the shield returned. The Shieldbearer missed and the Pursuer hit once. All four retained scenarios exited 0 with the 120 FPS cap. The four shortcut targets and arguments were read back. The manual launches omit the test command. Superseded packages were removed.
