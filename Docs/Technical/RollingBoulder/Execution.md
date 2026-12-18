# Step 68 · Rolling Boulder

2026-12-18 · [Design](../../GameDesign/Mechanics/Expeditions/Traps/RollingBoulder.md) · [Acceptance](../Roadmap/FurtherMechanics.md#step-68) · Player accepted the final trial on 2026-12-18.

## Runtime

The generator admits a straight 24 m hall with opposite openings. The local Y axis follows the route. Positive X points from the right wall to the left wall. The wall installer makes a 420 × 360 cm recess in the right wall, keeping a solid back even at a capped opening. The starting fence and receiver explain the two endpoint blockers. The 310 cm stone fits below the 520 cm walls. Tiers II and III admit a pair of Pursuers from opposite approaches.

The [shared dimensions](../../../GirlSavior/Source/GirlSavior/Expeditions/Traps/GirlSaviorBoulderDimensions.h) align the sweep, art, crossing and tests. Five flush tiles span X ±270 and Y −960 to −860 cm. Two tiles on each side run from the jambs to this crossbar at |X| 170–270 and Y −1160 to −960 cm. The central landing remains clear and every path into the room crosses the trigger. It sweeps foot positions, including dash travel. The first footfall latches the plate until the encounter can reserve the dangerous attack slot. The saved delay accounts for lateral offset within the entrance. The nominal centre-line delay is 0.72 s. The stone travels 2,045 cm in 3.07 s at baseline walk speed. The clock scales with ordinary walk speed, ignoring dash velocity. Checkpoints store remaining nominal time and processed target IDs. Restore reserves the slot before enemy activation and does not replay the final impact.

Each eligible target takes 50 physical damage before mitigation. A survivor receives up to 300 cm of swept displacement over 0.4 s along the horizontal contact normal. Blockers end the push. Dash protection consumes the contact and prevents displacement. Barrier absorption does not prevent displacement. Enemy kills retain hero credit.

The trial tracks both 190 cm lane edges during travel. A dash at activation, on approach or inside the lane qualifies. The hero must stay ahead of the boulder centre and avoid the swept body. A protected contact also disqualifies the crossing. The chest becomes visible and claimable on the far edge. A partial crossing resets on Continue at the safe marker. A missed roll remains spent.

## Manual review before acceptance

Each shortcut made an isolated campaign copy. Run straight through the plate and compare with a fresh run using Left Shift during the approach. Continue beyond the opposite edge. The chest appears on the right as soon as the hero clears the lane. Interact with it using E.

| Start | Card | Hero level | Seed | Roll yaw |
| --- | --- | ---: | ---: | ---: |
| I | Hunt | 1 | 9 | 0° |
| I trial | Hunt | 3 | 41 | −90° |
| II | Liora | 6 | 1 | 0° |
| III | Liora | 8 | 28 | 0° |

## Immediate trial reward

The previous crossing check discarded dash history until the hero reached the lane and treated the leading tip of the sphere as a flat wall across its entire width. A dash on approach could carry the player safely across but fail the hidden timing test. The plate and approach now record the dash. The swept sphere handles contact, and the crossing checks that the stone has not passed the hero. An actual hit, crossing behind the stone or walking without a dash still fails.

The old chest waited for the stop and another 0.28 s. The crossing now publishes `Rolling.TrialComplete`, reveals the chest and requests the checkpoint on the same update. Only this earned trial can be claimed during active travel. Applying a verified live claim leaves the running audio, contact set, impulses and attack slot alone. Stopping changes the motion state without granting a second reward.

The [editor run](../../../GirlSavior/Saved/BoulderTestsP/index.json) passed all 327 cases, including 24 with warnings. Regression coverage includes an approach dash, a near miss, immediate visibility in both directions, a moving claim and an invalid claim without crossing. [PIE](../../../GirlSavior/Saved/Step68Evidence/ChestP/Walk.log) recorded the [closed chest](../../../GirlSavior/Saved/Step68Evidence/ChestP/Saved/Passage60/68ClosedEarly.png) with 1.705 nominal seconds left and the [claim](../../../GirlSavior/Saved/Step68Evidence/ChestP/Saved/Passage60/68ClaimEarly.png) with 0.832 s left. Keep checks on the crossing frame and on both sides of Continue. Inspecting only the final pose missed the regression.

## Win64 Development G · immediate reward

The [current archive](../../../GirlSavior/Saved/BoulderPackageG.log) passed all four cold previews and [manual handoff](../../../GirlSavior/Saved/Step68Evidence/G-ManualHandoff/Walk.log) at 120 FPS. The four links targeted G before cleanup. [Approach dash](../../../GirlSavior/Saved/Step68Evidence/G-ApproachDash/Walk.log) started 0.336 s after pressure activation and the [reward was available](../../../GirlSavior/Saved/Step68Evidence/G-ApproachDash/Saved/Passage60/68ClosedEarly.png) with 1.790 s remaining. [Dash through the plate](../../../GirlSavior/Saved/Step68Evidence/G-PlateDashTrial/Walk.log) left 1.737 s at reveal.

The [closed reward](../../../GirlSavior/Saved/Step68Evidence/G-Closed/Walk.log) and [claim](../../../GirlSavior/Saved/Step68Evidence/G-Opened/Walk.log) both reached durable checkpoints before the wall impact. [Closed Continue](../../../GirlSavior/Saved/Step68Evidence/G-Resume-Closed/Walk.log) and [claimed Continue](../../../GirlSavior/Saved/Step68Evidence/G-Resume-Opened/Walk.log) restored the active stone, attack slot, exact bag and chest eligibility through to rest.

## Win64 Development F · walkable entrance tiles

The blue outline in the review marked the path of pressure tiles. The previous revision interpreted it as blocking geometry. Both blocking boxes and their navigation obstacles have been removed. The stone and bronze tiles form one open U with the opening toward the door. The whole surface depresses 3 cm on first contact. The three swept trigger rectangles use the same dimensions as the mesh. Keep the centre landing and the old outer tips inactive.

[Build F](../../../GirlSavior/Saved/BoulderPackageF.log) · [Trial entry](../../../GirlSavior/Saved/Step68Evidence/F-Preview-I-Trial/Saved/Passage60/68Ready.png) · [Automation](../../../GirlSavior/Saved/BoulderTestsO/index.json) passed all 327 cases, including 24 with warnings. The geometry test checks the plate perimeter and open centre. The movement test checks free capsule travel and activation across both arms, corners and central crossing.

[PIE](../../../GirlSavior/Saved/Step68Evidence/PlateArmO/Walk.log) and [Win64 dash](../../../GirlSavior/Saved/Step68Evidence/F-SideDash/Walk.log) crossed the negative-X arm. [Win64 walking](../../../GirlSavior/Saved/Step68Evidence/F-Bypass/Walk.log) crossed the opposite arm. Both Win64 runs triggered at the approach without touching the central row and reached beyond the outer edge at |X| = 270 cm. A successful side test requires both trigger activation and unobstructed travel.

## Superseded Win64 E · entrance parapets

The old 860 cm plate left a 240 cm approach from the threshold, enough to turn around either end without touching the trigger. Two 44 × 200 × 90 cm stone parapets continue the jambs to the near plate edge and preserve all 340 cm of clear entry width. The static channel mesh and the two navigation blockers use the same bounds. The plate still detects actual footfall. A player may back out before the plate or wait safely beyond it.

The [editor tests](../../../GirlSavior/Saved/BoulderTestsN/index.json) passed all 327 cases, 24 with warnings. The four boulder cases were clean. Capsule sweeps cover both ends and the middle of each parapet. [Rendered PIE](../../../GirlSavior/Saved/Step68Evidence/GuideN/Walk.log) and [Win64 E](../../../GirlSavior/Saved/Step68Evidence/E-Bypass/Walk.log) tried walking and dashing against both sides before crossing along the edge. All four Win64 stops were at |X| = 135.9 cm with the plate still ready. Advancing along the guide then fired it. The historical Bypass scenario now tests that the bypass is closed.

[Build E](../../../GirlSavior/Saved/BoulderPackageE.log) · [Entry view](../../../GirlSavior/Saved/Step68Evidence/E-Preview-I-Trial/Saved/Passage60/68Ready.png)

The four shortcuts used E after verified cold starts on [I](../../../GirlSavior/Saved/Step68Evidence/E-Preview-I/Walk.log), [trial](../../../GirlSavior/Saved/Step68Evidence/E-Preview-I-Trial/Walk.log), [II](../../../GirlSavior/Saved/Step68Evidence/E-Preview-II/Walk.log), [III](../../../GirlSavior/Saved/Step68Evidence/E-Preview-III/Walk.log) and [input handoff](../../../GirlSavior/Saved/Step68Evidence/E-ManualHandoff/Walk.log). The plate stayed ready until movement. [Pursuer activation](../../../GirlSavior/Saved/Step68Evidence/E-WinEnemy/Walk.log) and [timed crossing with a single chest claim](../../../GirlSavior/Saved/Step68Evidence/E-Opened/Walk.log) passed. Keep the two lateral movement attempts in the entrance test whenever the door width, plate reach or dash collision changes.

## Cross-room revision

The old emitter used individual triangle normals and local projections. At Torch distance the light broke into bright facets. The rock now uses shared area-weighted normals at coincident positions and a continuous octahedral projection. Check both lighting and seams from multiple angles. The pocket keeps a visible rising fence after the grate opens. The wall damage uses one-sided tapered faces so a faded foreground wall cannot leave floating rods. Check the near and far wall orientations for future attachments.

[Editor build](../../../GirlSavior/Saved/BoulderBuildL.log) and [full Automation](../../../GirlSavior/Saved/BoulderTestsM/index.json) passed 327 tests, 24 with warnings. The [focused run](../../../GirlSavior/Saved/BoulderTestsL.log) covered four orientations, solid/capped wall admission, backed pocket geometry, shared normals, latch restore and 18 straight trajectories at 30 and 120 Hz across three entry offsets and three speeds (500, 565 and 650 cm/s). The final mesh samples used 16,141–16,397 triangles across 18–21 sections. These counts do not measure GPU time.

[PIE](../../../GirlSavior/Saved/Step68Evidence/PIEPlateK/Walk.log) verified a timed dash and one-time reward on the first revision. The first [receiver frame](../../../GirlSavior/Saved/Step68Evidence/DetailK/Saved/Passage60/68DetailReceiver.png) exposed floating branches. Their replacement disappears from the [rear](../../../GirlSavior/Saved/Step68Evidence/DetailL/Saved/Passage60/68DetailReceiver.png) and stays visible on the [room-facing wall](../../../GirlSavior/Saved/Step68Evidence/WallL/Saved/Passage60/68DetailReceiver.png). The [fence](../../../GirlSavior/Saved/Step68Evidence/DetailL/Saved/Passage60/68DetailGrate.png) marks the blocked pocket after release.

## Win64 Development D · pressure plate

[Build](../../../GirlSavior/Saved/BoulderPackageD.log) SHA-256 `7422E8F3907DAAA88DE3628010BF85A485C6A7DA87757DB92C8A8B6EADDC6EED`. Four isolated earlier banks were checked against this binary before updating the shortcuts. [Quiet](../../../GirlSavior/Saved/Step68Evidence/D-Preview-I/Walk.log), [trial](../../../GirlSavior/Saved/Step68Evidence/D-Preview-I-Trial/Walk.log), [II](../../../GirlSavior/Saved/Step68Evidence/D-Preview-II/Walk.log), [III](../../../GirlSavior/Saved/Step68Evidence/D-Preview-III/Walk.log) and [manual handoff](../../../GirlSavior/Saved/Step68Evidence/D-ManualHandoff/Walk.log) passed. The start puts the hero 1.5 m short of the pressure plate. Both mixed previews committed two Pursuers. These runs used D3D11 and a 120 FPS cap.

- [Straight run](../../../GirlSavior/Saved/Step68Evidence/D-Hit/Walk.log) produced exactly one 50 HP hit and 300 cm of displacement. A [dash over the trigger](../../../GirlSavior/Saved/Step68Evidence/D-EarlyDash/Walk.log) and a [Pursuer](../../../GirlSavior/Saved/Step68Evidence/D-Enemy/Walk.log) both fired the plate. The latter was placed near the plate and approached the stationary hero under normal pursuit.
- [Timed dash and claim](../../../GirlSavior/Saved/Step68Evidence/D-Opened/Walk.log) passed. A [dash behind](../../../GirlSavior/Saved/Step68Evidence/D-Miss/Walk.log) did not earn the chest. [Active Continue](../../../GirlSavior/Saved/Step68Evidence/D-Resume-Active/Walk.log) retained the hero contact and freed the slot in an empty hall. [Closed](../../../GirlSavior/Saved/Step68Evidence/D-Resume-Closed/Walk.log) and [claimed](../../../GirlSavior/Saved/Step68Evidence/D-Resume-Opened/Walk.log) restores matched the bag.
- The [registered wave kill witness](../../../GirlSavior/Saved/Step68Evidence/D-Kill/Walk.log) staged two wounded Pursuers on the lane. The hero walked onto the plate. The stone killed both and credited two XP and one Echo Thread. This isolates attribution from the timing of a live lure.

The [two-way bypass](../../../GirlSavior/Saved/Step68Evidence/D-Bypass/Walk.log) left the plate ready. The [reverse dash](../../../GirlSavior/Saved/Step68Evidence/D-ReverseDash/Walk.log) used far-side staging after a real plate press and earned the chest. The second queue skipped a duplicate label without overwriting the first result.

## Earlier layout selection

The [catalog reload](../../../GirlSavior/Saved/BoulderVerify.log) checked all seven missions. The [seed sweep](../../../GirlSavior/Saved/BoulderTestsB.log) found all four variants. [PIE trial A](../../../GirlSavior/Saved/Step68Evidence/PIETrialA/Walk.log) passed the physical approach through the galleries, release, crossing and one-time delivery after staging the hero beside the lever.

Cold preview checks cover [I](../../../GirlSavior/Saved/Step68Evidence/B-Preview-I/Walk.log), [trial](../../../GirlSavior/Saved/Step68Evidence/B-Preview-I-Trial/Walk.log), [II](../../../GirlSavior/Saved/Step68Evidence/B-Preview-II/Walk.log) and [III](../../../GirlSavior/Saved/Step68Evidence/B-Preview-III28/Walk.log). Seed 1 on III put a spawn slot in frame and the wave director cancelled the reservation. Seed 28 preserves the off-camera spawn rule and committed two Pursuers on both [fresh entry](../../../GirlSavior/Saved/Step68Evidence/B-Ready-III28/Walk.log) and Continue. Check the committed group size as well as the room profile when selecting combat previews.

The first surface lost its inlays under the base Torch. A dedicated lit material now separates the dark channel, abrasion, pits, engraved metal and the rock's fracture mask. For future floor cues, compare the lightest local Torch position as well as a distant view. Keep the interaction and crossing boundaries aligned with the visible marks.

## Revision after player review

The player identified the old paired trails and the ambiguous after-stop arrow. The [wake shader](../../../GirlSavior/Tests/BoulderWake.ush) uses elapsed time since the stone passed each point on the runway. This keeps the haze fixed to the ground as it billows and fades. A second band leaves a narrow scar in the floor finish. [Material verification](../../../GirlSavior/Saved/BoulderWake.log) · [Motion](../../../GirlSavior/Saved/Step68Evidence/WakeG/Saved/Passage60/68Roll.png) · [Settling](../../../GirlSavior/Saved/Step68Evidence/WakeG/Saved/Passage60/68Stop.png)

The procedural audio now layers filtered gravel, irregular slab impacts and low resonances. The old route markers and post-stop arrow have been removed. The [muted PIE run](../../../GirlSavior/Saved/Step68Evidence/PIETrialG/Walk.log) crossed during travel and claimed the chest. The [focused tests](../../../GirlSavior/Saved/BoulderTestsG/index.json) cover protected dash, barrier overflow, swept group damage, once-only impact, oblique movement through the lane, both timing errors and persisted success. Geometry samples used 11,032–12,440 triangles across 17–20 sections.

The [rendered kill witness](../../../GirlSavior/Saved/Step68Evidence/KillG/Walk.log) used two registered Pursuers from the tier II finite wave. It staged both on the lane, stopped their movement and wounded them to 12 HP through damage resolution. The live lever and rolling stone produced two lethal hits, two hero credits, two XP events worth one each and one Echo Thread. The entire bag and room ledger matched the expected result. The ordinary room profile awards one material per pair. [Result frame](../../../GirlSavior/Saved/Step68Evidence/KillG/Saved/Passage60/68KillResult.png)

Keep the profile and [runner](../../../GirlSavior/Tests/RunBoulder68.ps1) isolated. Use MainMenu Continue for restored standalone sessions. Direct startup on SeamlessWorld bypasses that flow. The [shortcut script](../../../GirlSavior/Tests/PrepareBoulder68Preview.ps1) checks earlier templates against the archived executable and the source bank hashes.

## Earlier Win64 Development C

[Package C](../../../GirlSavior/Saved/BoulderPackageC.log) was the pre-plate manual archive. Cold checks verified [I](../../../GirlSavior/Saved/Step68Evidence/C-Preview-I/Walk.log), [trial](../../../GirlSavior/Saved/Step68Evidence/C-Preview-I-Trial/Walk.log), [II](../../../GirlSavior/Saved/Step68Evidence/C-Preview-II/Walk.log), [III](../../../GirlSavior/Saved/Step68Evidence/C-Preview-III/Walk.log) and [input handoff](../../../GirlSavior/Saved/Step68Evidence/C-ManualHandoff/Walk.log). Runs used D3D11 and a verified 120 FPS cap.

- [Full Automation](../../../GirlSavior/Saved/BoulderTestsH/index.json) passed 327 tests, including 25 with warnings. The four boulder tests were clean. [Additional coverage](../../../GirlSavior/Saved/BoulderTestsI/index.json) passed after exercising a glancing blow and a receiver blocking the push. The seed test logged an unrelated empty toolset warning.
- [Hero hit](../../../GirlSavior/Saved/Step68Evidence/C-Hit/Walk.log) recorded 100 to 50 HP and one contact. Sampled XY positions changed from (14793.55, −5555.00) to (14780.11, −5255.30) cm, a 300 cm displacement. [Two kills](../../../GirlSavior/Saved/Step68Evidence/C-Kill/Walk.log) repeated the exact XP and material check in the cooked game. [Reward frame](../../../GirlSavior/Saved/Step68Evidence/C-Kill/Saved/Passage60/68KillResult.png)
- [Successful crossing and claim](../../../GirlSavior/Saved/Step68Evidence/C-Opened/Walk.log) and [cold bag comparison](../../../GirlSavior/Saved/Step68Evidence/C-Resume-Opened/Walk.log) passed. [Late crossing](../../../GirlSavior/Saved/Step68Evidence/C-Miss/Walk.log) left the reward hidden and unavailable.
- [Closed reward](../../../GirlSavior/Saved/Step68Evidence/C-Closed/Walk.log) survived [Continue](../../../GirlSavior/Saved/Step68Evidence/C-Resume-Closed/Walk.log). The [mid-roll fixture](../../../GirlSavior/Saved/Step68Evidence/C-Active/Walk.log) accelerated a first-room crossing after the hit. [Cold restore](../../../GirlSavior/Saved/Step68Evidence/C-Resume-Active/Walk.log) retained the hero contact and released the attack slot in an empty hall.

Player acceptance, uncoached readability, sound balance and timing the lure against freely moving opponents remain with [GS-041](../../OpenItems/GS-041-ExpeditionTrapsPlaytest.md). The base Torch still clips highlights near the hero.

## Player acceptance and cleanup

On 18 December 2026 the player confirmed the immediate chest worked and accepted step 68. Removed the stage builds, temporary profiles, launchers and 270 isolated test saves. Verified the stage workspace was gone. Retained [build hashes](../../../GirlSavior/Saved/Step68Evidence/Builds.csv), [cleanup counts](../../../GirlSavior/Saved/Step68Evidence/Cleanup.txt), logs, automation reports and captures. The main campaign was untouched.
