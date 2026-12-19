# Step 78 · Rift Weaver

19 December 2026 · [Roadmap](../Roadmap/EnemyMechanics.md#step-78) · [Design](../../GameDesign/Mechanics/Enemies/RiftWeaver/README.md) · [GS-033](../../OpenItems/GS-033-EliteEnemiesPlaytest.md) · Accepted by the player on 19 December 2026

## Manual starts (retired)

Former location `GirlSavior/Saved/Step78/Acceptance/Preview`. Each shortcut uses its own profile, DX11, Russian text, 1280 × 720 and a local 120 FPS limit.

1. Solo. Walk perpendicular to the dashed edges. On another attempt stand still to take one hit. The pillar cuts one end short. Approach within 3 m, watch the exit and shoot the Weaver during recovery. Try to occupy the exit before the transfer.
2. Muted solo. The first warning starts a six-second dash cooldown. Walk clear and wait for expiry.
3. Mixed. Two Pursuers can swipe while the Weaver owns the shared dangerous attack window.
4. Select Continue in the menu and resume the paused expedition. Rescue.Liora, seed 0, level 5, 23 rooms, Detour.1.End, east entrance. Wound the Weaver, retreat and re-enter. Check health and threat cleanup. Kill it, revisit and Continue. The automatic material reward is paid once. An upgrade choice is a separate chance roll.

## Scope and implementation

The developer launch flag `-RiftWeaver78` selects the Weaver in marked SpurElite rooms for both admission and restore. Keep this flag on this isolated profile. Standard expedition rosters and the Hunt target are unchanged. The two test maps use a primitive silhouette and temporary sounds pending Blender production.

Arena bounds, return movement, damage, enemy credit and automatic reward use existing combat systems. The Weaver owns the dangerous slot independently of its movement. Its checkpoint stores the fixed strip, warning or active phase, overlapping Step destination, recovery and cooldowns. Only the new authored role appends Step data to the enemy record. The preview uses the room ID for the upgrade ledger so a defeated actor is unnecessary at restore.

## Reproduction and lessons

Build GirlSaviorEditor Win64 Development with UE 5.9. Run [AuthorRiftWeaver78.py](../../../GirlSavior/Tests/AuthorRiftWeaver78.py) with ExecutePythonScript. Build Win64 Development with PackageGirlSaviorWin64.ps1 in a fresh output root. Run [packaged scenarios](../../../GirlSavior/Tests/RunRiftWeaver78QA.ps1) and [prepare shortcuts](../../../GirlSavior/Tests/PrepareRiftWeaver78Preview.ps1) with the isolated branch banks.

Moving a start from a doorway into an arena left the old entry trigger behind. Match the activation volume to the playable area and verify the active state in the first frame. Automatic exposure also washed out the first warning before the camera adapted. The two fixtures now fix exposure locally. Check the first warning as well as a later active frame under the base Torch. A mixed test must challenge the dangerous slot directly since ordinary melee can start concurrently.

A first-entry fixture moved the checkpoint marker to a terminal branch but retained Waiting from the original entrance. That state requires the hero to reach the original room before combat starts. BranchPrepare now sets the active combat flag with the marker. Verify the resumed guardian attacks before handing out a skipped-entry profile.

## Verification

GirlSaviorEditor and Win64 Development built successfully. All 341 Automation cases passed, 25 with warnings. The two startup condition errors also occurred on Step 77. See `GirlSavior/Saved/AutomationRuns/inspect-bii83sr7/Summary.json`. Final executable SHA-256 `59C645105D3792CE992EB7D2E1EB4AE2914D35972D02534BC19369601A5D9582`.

All eight packaged cases passed with exit 0 at 120 FPS. See `GirlSavior/Saved/Step78Evidence/AcceptanceQA`. Walk covered 146.6 cm with 5.09 s of dash cooldown left. The seam expired after 2.008 s. Contact reduced health from 100 to 84. Free and occupied exits resolved after 0.608 and 0.601 s with 0.700 s recovery and 7 s cooldown. The same seam still held its slot. Mixed rejected competing requests while allowing Pursuer swipes. The branch retained 128 HP across retreat and credited the kill and material award once, including a separate Continue process. Both manual save banks matched the prepared originals by hash. A separate launch with shortcut 02 settings and the Walk probe confirmed the first cooldown.

The first Editor walk covered 94.7 cm under load and missed the probe's 95 cm clearance requirement. The repeat covered 144.3 cm. The final probe starts walking at 0.20 s instead of 0.28 s and keeps the clearance requirement. In color and grayscale the bright floor weakens a few cross stitches, but both edges remain readable. The branch capture occurs on retreat and only the logs establish the branch warning. Probe hits used direct damage specs. The automated runs did not verify manual shooting, sound or a mid-Step save round trip.

To reproduce the branch, run `RunRiftWeaver78QA.ps1 -Scenario BranchPrepare` with a fresh profile and pass the resulting Result.json as `-BranchProfileResult` to the Branch scenario. Supply its original BranchPrepare UserDirectory and ProfileId as `-BranchSourceUserDir` and `-BranchSourceProfile` when preparing the shortcuts.

## Acceptance and cleanup

The player confirmed correct behavior and accepted Step 78 on 19 December 2026. Verified the executable hash and removed GirlSavior/Saved/Step78, including the build, four shortcuts and six isolated save files. Confirmed the directory was absent. The eight packaged results, logs and frames remain in GirlSavior/Saved/Step78Evidence.
