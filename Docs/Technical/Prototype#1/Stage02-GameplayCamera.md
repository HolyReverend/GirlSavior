# Stage 2 — Gameplay Camera Implementation Plan

Completed-stage checklist. Use [current architecture](../Architecture.md) for shared contracts. Read dated audit/execution sections only for historical evidence; a recorded pass is not a current test result.

> During implementation, use the project's `stage-orchestrator` workflow. Use the camera scenario in Step 7 for acceptance.

**Goal.** Keep the hero and the immediate combat space readable in `Demo.umap` while the hero moves, turns, and crosses a doorway. The view keeps one perspective lens and heading across the level.

**Prerequisite.** [Stage 1](Stage01-CharacterMovement.md) delivers `AGirlSaviorPlayerCameraManager`, the screen-relative WASD basis, and a playable greybox in `Content/Maps/Demo.umap`. This stage extends that camera. Stage 3 consumes the resulting frame for aiming, and Stage 5 exercises follow at dash speed.

**Sources.** [Prototype plan](ImplementationPlan.md) · [Camera design](../../GameDesign/Mechanics/Player/GameCamera.md) · [Aim design](../../GameDesign/Mechanics/Player/CharacterAIM.md) · [Project layout](../../../Codex/ProjectLayout.md)

## Step 1 — Keep the camera in the existing gameplay path

- [x] Extend `AGirlSaviorPlayerCameraManager::UpdateViewTargetInternal` to calculate the prototype pawn's `FMinimalViewInfo`. Use the capsule center for framing, with heading from the same `ViewRotation` that `ToWorldMoveIntent` uses. Keep the normal engine path for other view targets. Carry the same view target across room transitions and use the connected-room framing in Step 2. [Epic camera update API](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/APlayerCameraManager/UpdateViewTargetInternal?application_version=5.8)
- [x] Store the shared camera tuning in `/Game/Data/DataAssets/DA_CameraManager` (`UGirlSaviorCameraSettings`). Expose only its `CameraSettings` reference as an editable camera-manager class default. Create `Content/Blueprints/Core/BP_CameraManager.uasset` and set it as the camera manager class in `BP_PlayerController`. Start with the values below. Tune FOV and distance together in `Demo` and apply the chosen pair to all rooms. Use perspective with `AspectRatio_MaintainXFOV` and an unconstrained viewport aspect ratio. Camera heading comes from the fixed view, and aim offset is zero throughout the prototype. [Epic view settings API](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/FMinimalViewInfo?application_version=5.8)

| Setting | Initial value |
| --- | --- |
| View rotation | Pitch **−35°**, yaw **45°**, roll **0°** |
| Horizontal FOV and follow distance | **45°**, **1600 cm**, carried forward as the first tuning pass |
| Follow settling time | **0.20 s** to remove 95% of the remaining horizontal error after stopping. Tune within **0.15–0.25 s**. |
| Hero screen margin | **20%** of width and height from each respective edge |
| Foreground fade | **0.15 s** for a full fade or restore, with **20%** coverage at full fade |
| Exterior wall inset | **100 cm** in Demo, approved |
| Nearby warning range | **300 cm** horizontal radius from the hero for occlusion checks in Demo, approved |

Native camera code stays in `Source/GirlSavior/Camera/` in the existing runtime module. Keep camera math in C++ and use level actor properties for room authoring.

## Step 2 — Frame connected Room Bounds

- [x] Use AGirlSaviorCameraRoomBounds membership boxes as yaw-only, query-free room geometry. Convert component transforms/extents into world-XY polygons; filter rooms by capsule-center height.
- [x] Union overlapping/touching footprints. Fill positive facing gaps strictly smaller than WallInset over their side overlap; physical collision is irrelevant. Preserve partial exterior walls, concave outlines and holes. Corner-only gaps without side overlap remain separate, as explicitly confirmed by the user.
- [x] Apply WallInset from DA_CameraManager only to the outer region contours, then choose the nearest preferred anchor inside that inset region. If a region is too small for any inset point, use the nearest original room centroid. The hero screen margin remains authoritative.
- [x] Cache placed rooms per loaded level and rebuild union geometry when transforms, extents, height eligibility or WallInset change. Gather nearby warnings from the same connected region.
- [x] Remove CameraDoorway actors/native class and the old per-room PivotCenter/PivotHalfExtent tuning. Demo retains its two rooms, physical doorway, warning and foreground fixture.

## Step 3 — Smooth follow and cap screen lag

- [x] Store the last camera anchor. For normal follow, approach the preferred pivot in XY using `Alpha = 1 − exp(−ln(20) * DeltaTime / SettleSeconds)`. Use the current hero height for the anchor's Z. The blend approaches a fixed target without overshoot and removes 95% of the horizontal error in one settle interval. Snap any remaining XY error under **1 cm** to the preferred pivot before applying the screen margin.
- [x] Build the candidate POV at `Anchor − ViewRotation.Vector() * FollowDistance`. Construct `FSceneViewProjectionData` with the owning local player's raw viewport rectangle, the candidate camera origin, and UE's inverse camera rotation and axis remap from the installed `LocalPlayer.cpp`. Set the raw rectangle with `SetViewRectangle` before deriving the constrained rect. Pass a copy of the candidate POV through `FMinimalViewInfo::CalculateProjectionMatrixGivenView` with the same axis constraint used for rendering. Inside this update, build projection from the candidate POV because the local player's camera cache still contains the prior view. [Epic projection matrix API](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/FMinimalViewInfo?application_version=5.8)
- [x] Project the hero's capsule center into the candidate view. Inset the constrained view rectangle by the configured per-axis margin, giving an initial normalized range of **[0.20, 0.80]** on both axes. Require a finite projection with positive depth and explicitly test the inset rectangle. If the hero falls outside, find the smallest useful correction toward a hero-centered anchor using **eight bisection iterations**. Start with the proposed anchor as the failing endpoint and the validated centered anchor as the passing endpoint. Reuse the rotation, projection matrix, and rect during the probes and vary only camera origin. Use the passing endpoint. If projection data is unavailable or the centered endpoint fails validation, use the centered anchor and report invalid tuning if a usable viewport still cannot frame it. Keep this corrected anchor as the input to the next frame's follow. Apply it after shared-region framing and smoothing so the hero stays inside the margin even when the camera has to move beyond the preferred room bounds.
- [x] Set the final anchor and lens on `OutVT.POV`. Keep the gameplay lens and transform free of later camera modifiers that would invalidate the screen-margin calculation.

## Step 4 — Handle spawn, reposition, and current-frame consumers

- [x] Initialize follow on the first valid hero view, on view target replacement, and on return from a different view target. Add `RequestFollowSnap()` for an explicit same-pawn teleport or scripted return. At the next camera evaluation, resolve the destination room from the new location, build its preferred pivot directly, and apply the screen-margin correction. Update both the current view and stored follow anchor in that evaluation. Call `SetGameCameraCutThisFrame()` for this immediate change. Use ordinary follow smoothing when crossing connected room boundaries.
- [x] For local occlusion, use `UpdateCamera` after `Super::UpdateCamera` has cached the frame. Read `ULocalPlayer::GetProjectionData` from the same game viewport and use its view origin, constrained view rect, and view-projection matrix. For Stage 3, document the consumer order as movement → final camera cache → aim in `TG_PostUpdateWork`. Screen coordinates are absolute viewport pixels, with validity checked against the constrained view rect. The standard follow view is shared by expedition and shelter. A later dialogue presentation can return to the gameplay view and request a snap if the hero was repositioned. [Epic Actor Ticking](https://dev.epicgames.com/documentation/unreal-engine/actor-ticking-in-unreal-engine) · [Epic LocalPlayer API](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/ULocalPlayer?application_version=5.8)

## Step 5 — Fade foreground geometry that hides the hero or warning

- [x] In **Project Settings → Collision**, add a `CameraOcclusion` trace channel with default response **Ignore**. Define one matching native channel constant. In `Content/Blueprints/Core/`, create `BP_ForegroundOccluder` with three parts. A gameplay blocker keeps the full obstacle collision. A low opaque mesh or outline shows the obstacle boundary. A tagged `CameraFade` upper mesh is Query Only and responds **Overlap** to `CameraOcclusion`, with other responses set to Ignore on that mesh.
- [x] Under `Content/Art/Materials/`, create `M_PrototypeCameraFade` for the upper mesh. Read a scalar `OcclusionFade` from Custom Primitive Data index **0**, with zero meaning fully visible. Feed `1 − OcclusionFade` into `DitherTemporalAA` and use its output as the opacity mask. Keep the boundary mesh visible throughout the fade. [Epic Custom Primitive Data](https://dev.epicgames.com/documentation/unreal-engine/storing-custom-data-in-unreal-engine-materials-per-primitive)
- [x] In the camera's post-cache update, gather the body center and active warning centers from rooms in the resolved connected region. Use only warnings within the configured nearby radius. For each on-screen point, run `LineTraceMultiByChannel` from the final view origin to the point and collect tagged hit components in one set. Ignore the hero and warning actors as query sources of obstruction. Process the hit array even when the return value is false, since overlap-only hits do not produce a blocking result. [Epic multi-trace behavior](https://dev.epicgames.com/documentation/unreal-engine/using-a-multi-line-trace-raycast-by-channel-in-unreal-engine)
- [x] Track affected components by weak reference. Move their fade amount toward one while obstructing a sample and back to zero when clear. Advance the progress by `DeltaTime / FadeSeconds`, clamped to the target. Write `FadeProgress * (1 − MinimumCoverage)` through `SetCustomPrimitiveDataFloat(0, Value)`. Restore faded components on camera cut, view target exit, or `EndPlay`, and prune destroyed entries. After a cut, evaluate the new view and apply its current fade set immediately. Collision remains controlled by the separate blocker. [Epic primitive data setter](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UPrimitiveComponent/SetCustomPrimitiveDataFloat?application_version=5.8)

## Step 6 — Place a readable warning fixture

- [x] Create `BP_PrototypeWarningFixture` in `Content/Blueprints/Core/`. Use a clearly visible floor marker and a timed cosmetic impact cue, with **0.8 s** of warning as the first tuning value. Use the fixture actor's hidden state to signal when its marker is active. Set its origin at the marker center and assign it to the room's warning list.
- [x] In `Demo`, arrange a trigger near the doorway and a warning position inside the reachable play area. Keep the simulated source out of frame from the test approach. Place the tagged foreground obstacle so that one section of the approach exercises fade for the hero and another can exercise fade for the active floor warning. The fixture provides timing and visibility evidence for the camera stage.

## Step 7 — Build and run one camera acceptance scenario

- [x] Build `GirlSaviorEditor Win64 Development` using the existing prototype build command. In PIE, use `Demo.umap` and compare the first framing pass at **16:9** and **4:3**. Run the following route once at **4:3**. Use `ShowDebug Camera` and temporary viewport coordinates or traces if measurements are needed.

| Route segment | Expected result |
| --- | --- |
| Open room | Walk, reverse, and stop. Heading, FOV, and distance stay fixed. The capsule center stays within the 20% inset and the view settles without overshoot within 0.15–0.25 s after the pawn stops. |
| Small room and doorway | Cross the doorway and reverse partway through it. Framing stays continuous in both directions. The hero, exit, and active warning stay readable on the planned approach. |
| Foreground blocker and warning | Trigger the warning with its source offscreen. The upper obstacle fades when it hides the hero or warning and restores as the line clears. The boundary stays visible and the obstacle still blocks walking. The warning appears before the cosmetic impact. |
| Explicit reposition | Reposition the same pawn to the other room and call `RequestFollowSnap()`. The first updated view frames the destination and reflects the new occlusion state. |

- [x] Record the selected FOV and distance, build result, and observations from the route in the Stage 2 Project work report. Carry the final viewport and tick order to Stage 3. Verify the camera at dash speed in Stage 5.

## Historical execution on 2026-11-07

This section records the doorway geometry, pivot behavior, and tuning from the 2026-11-07 run. Steps 1–7 describe the current implementation and approved Demo settings.

- **State:** accepted on 2026-11-07 after technical checks and the user's manual confirmation: «Пройдено — всё работает». The user authorized Stage 2 in the existing checkout. No commit or push.
- **Baseline:** Stage 1 accepted. Initial sandbox Git access failed, so affected baseline file hashes were saved to `GirlSavior/Saved/Stage2/Baseline.json`. Read-only Git outside that shell later confirmed main at `8fd94e0fd49bc0b49004280400b9438524d5bc94`. A complete initial dirty-state inventory was unavailable; existing Archive/report folders were preserved.
- **Delivered:** room pivot clamps, position-driven reversible doorway blend, exponential XY follow, eight-probe screen-margin correction from the candidate POV, explicit snap/camera cuts and return-from-other-target reset. Post-cache occlusion processes overlap-only trace results, fades Custom Primitive Data and restores on clear/cut/exit/EndPlay.
- **Selected tuning:** perspective, pitch −35°, yaw 45°, horizontal FOV **45°**, follow distance **1600 cm**, MaintainXFOV, unconstrained aspect, settle **0.20 s**, per-axis margin **20%**, fade/restore **0.15 s**, full-fade coverage **20%**, nearby warning radius **1000 cm**. Aim offset remains zero. The same lens is used in both rooms; the user subsequently accepted the manual route.
- **Demo:** original floor, PlayerStart, Stage 1 wall and movement markers preserved. Small room floor spans X=1200–2400, Y=−500–500; membership boxes meet at X=1200 without a volume overlap. The original doorway spanned X=1000–1400, Y=−220–220, with +X toward the small room; the follow-up correction below expands its camera coverage. The small preferred pivot is centered at (1800,0) with half extents (90,100). The doorway endpoints use their respective room pivots. Warning at (1650,100,0), trigger centered at (1170,0,100), foreground at (1410,−140,150), yaw 45°, exit marker at (2300,0). Cosmetic source at (3200,−1200) is outside the reviewed approach frame.
- **Build — Pass:** final closed-editor `GirlSaviorEditor Win64 Development`, UE 5.8.4, exit 0, UBT Succeeded, no sources changed during build. Log: `GirlSavior/Saved/PinWright/builds/7d99425eddae40aabf429cc60f47e4ea/build.log`, 4.32 s. Installed engine Character.h emits its existing deprecated GetMovementBase warning.
- **Camera behavior — Pass:** `GirlSavior.TestCamera 960 720` and `GirlSavior.TestCamera 1280 720` each recorded **101 checks, 0 failures** after the final build. Evidence: `Saved/Stage2/Camera960x720.txt`, `Camera1280x720.txt`. Checks cover 95% settling at controlled 60/30 Hz, no overshoot, fixed heading/lens, margin under large displacements, independent room-anchor expectation, doorway endpoint continuity and interior reversal, explicit same-pawn snap, return from ACameraActor, hero/warning occlusion, intermediate/full fade, restoration and an actual capsule sweep hitting the blocker. These are synchronous camera evaluations in a real PIE viewport; they do not replace a physical-keyboard visual route.
- **Warning timing — Pass:** actual overlap trigger, world timers and rendered PIE world observed by `Tests/VerifyStage02Warning.py`: warning active immediately; hidden/impact first observed at **0.804325 s**; impact cleared at **0.954605 s** (duration **0.150280 s**); maximum observed sample interval **0.017769 s**. Evidence: `Saved/Stage2/WarningTiming.json`. Callback removed itself; subsequent tracker count zero.
- **Movement regression — Pass:** reran Stage 1 key-mapping/CMC capture and its existing evaluator. At 60 FPS: start 0.100000404 s, reverse 0.100000292 s, stop 0.083333895 s. At 30 FPS: start 0.100000300 s, reverse 0.100000501 s, stop 0.100000396 s. Both within the original one-update tolerance; no evaluator failures. Evidence: `Saved/Stage1/Acceptance.json`.
- **Visual/persistence — Pass:** inspected actual game-viewport captures `Saved/Screenshots/Stage2_Warning_4x3.png`, `Stage2_Warning_16x9.png` and `Stage2_Clear_4x3.png`. Hero, exit and orange warning are readable; upper dithered geometry restores when clear and the cyan boundary stays visible. Four material shaders compiled successfully. Cold restart confirmed saved camera Blueprint routing/defaults, fade material/channel response and valid room/doorway references: `Saved/Stage2/Persistence.json`.
- **Review — Pass after corrections:** independent Sol high reviewer inspected native camera/actor logic and tests. Fixed return history after ACameraActor, zero-delta fade expectation, nonzero exit-restoration precondition, independent preferred-room pivot assertion, intermediate fade timing and interior doorway reversal. Primary inspected integrated source, Git diff and evidence.
- **Attempts/limits:** initial feature probe failed as expected. The initial test placement used positional Python Rotator arguments and pitched the foreground; corrected to named yaw and reran successfully. Corrected material unnamed-input wiring, Vector.equals and Python visibility/enum API probes. One build request was refused while a gracefully quitting Editor still exited; retried after exit. All four actual builds succeeded. Logs retain those exploratory Python errors, two pre-init LogAutomationTest condition errors and the existing optional CommonUI viewport diagnostic; no error-free-log claim. Packaged build, dash-speed checks and Stage 3 aiming are NotRun.
- **Ownership/cost:** primary owned manager, integration, editor/build/assets, tests and reports. Two Sol low bounded workers owned the room/doorway and warning/foreground pairs; Sol high reviewer was read-only. No child delegation or concurrent shared-resource writers. Primary model/effort and token usage unavailable; observed work roughly 30 minutes, no savings claim.
- **Manual acceptance — Pass (user reported):** the user answered «Пройдено — всё работает» to the supplied 4:3 doorway/reversal/follow/foreground/warning/reposition route. No additional manual measurements were supplied.
- **Final state:** visible Editor remains open on Demo. A PIE session was active at the final readback, consistent with the user's manual test; left under user control. Zero unsaved packages and zero Python callbacks observed. Stages 3–5 remain outside this task.

### Stage 3 consumer contract

Movement runs before the final camera cache. Aim must consume that cache in **TG_PostUpdateWork**. Use the owning local player's game viewport and `GetProjectionData`; cursor/screen coordinates are **absolute viewport pixels** and must be validated against the constrained view rectangle. Use its origin and view-projection matrix. Candidate projection inside the camera update must not read the prior camera cache. Gameplay modifiers are suppressed for the prototype view so they cannot invalidate the margin.

### Manual acceptance route

The PIE probe for the approved Demo tuning samples the exposed room edge away from the annex junction and places the hero within the warning radius for the warning-only fade check. [GS-034](../../OpenItems/GS-034-PieCameraAcceptance.md)

1. Start Demo in a 960×720 PIE window (4:3). For a quick approach, open the PIE console and run `GirlSavior.CameraSnap 900 -300`.
2. Walk toward the doorway, stop/reverse, cross and turn back partway through the transition. The hero remains inside the 20% inset and the view settles calmly. Walk around the foreground blocker while checking its visible cyan boundary and collision.
3. Enter the doorway trigger: the orange floor warning appears before the cosmetic impact. Its source stays out of frame; the foreground upper mesh fades when it hides the hero or active warning and restores when clear.
4. Run `GirlSavior.CameraSnap 2200 0` on the same pawn. The first updated camera view must frame the new position with the correct occlusion state.
5. The user reported this route **passed** on 2026-11-07: «Пройдено — всё работает». Both technical verification and manual acceptance are complete.

Reproduction helpers are editor-only. `GirlSavior.TestCamera <width> <height>` writes the camera check report. `GirlSavior.CameraSnap <X> <Y>` teleports to floor height and requests a camera snap. Run `Tests/VerifyStage02Warning.py` with Unreal Editor Python during PIE for the asynchronous timing probe. `Tests/SetupStage02Camera.py` authors the original fixture and belongs in a separate project copy with Demo open. Use the saved Demo in the active checkout for current acceptance checks. [Editor workflow](../../../Codex/UnrealMCP.md)

## Historical doorway follow correction — 2026-11-07

The user later reported that follow stopped at the free passage. Inspection and a capsule sweep confirmed the physical opening is clear. The authored camera transition was too short: it covered X=1000–1400 while the large-room pivot stops at X=900 and the small-room pivot does not resume following until X=1710. Room clamping therefore produced stationary camera intervals at the approach and exit.

Corrected only the placed doorway's camera coverage: center **(1305,0,0)**, half extents **(405,220,300)**, spanning **X=900–1710**. Room memberships, preferred rectangles, physical walls, collision and the runtime camera algorithm are unchanged. Use the saved Demo to reproduce the corrected layout.

- **Red/green reproduction:** `Tests/VerifyStage02Doorway.py` moves the actual PIE capsule with sweep along Y=100, X=900→1800→900 and samples the final camera after 0.35 s at each stop. Before correction it found eight zero-advance intervals; after correction all 19 samples passed, with minimum camera advance 33.99 cm between route samples. Finite positions/advances are required; the bounded callback unregisters and restores the pawn on normal completion.
- **Regression coverage:** `GirlSavior.TestCamera 960 720` and `1280 720` now each pass **138 checks**. Added full approach/exit sweeps, camera advance in both directions, screen margin and a separate solid-wall framing check. Existing lens, fade, snap and room checks still pass. `GirlSavior.TestAim` passes **58 checks** at each aspect ratio.
- **Build/persistence:** closed-editor Development build succeeded, log `Saved/PinWright/builds/bb29b5272dfa4a7da63c1137106e7fde/build.log`. Cold restart verified the saved doorway center/extents and room references. Evidence: `Saved/Stage2/DoorwayFollowBefore.json`, `DoorwayFollowAfter.json`, `DoorwayFollow.json`, camera reports and Stage 3 aim reports.
- **Baseline/scope:** main at `0701fefec2e1577d90a07a57bc7a6c5a9937c809`, tracked baseline clean; existing untracked Archive/report folders preserved. No commit/push. Read-only bounded-worker audit confirmed the clamp interval and reviewed regressions; primary owned Editor, map edits, integration and verification.
- **Acceptance:** technical checks passed; the user subsequently confirmed the supplied manual forward/return doorway route: «Пройдено — остановки нет» (2026-11-07). The doorway follow correction is accepted. Packaged build and interrupted-PIE test cleanup were not checked.

## Shared camera settings asset

The shared implementation settings (view rotation, follow distance, horizontal FOV, settle time, hero screen margin, fade duration, minimum coverage and nearby warning radius and external wall inset) are authored in `Content/Data/DataAssets/DA_CameraManager.uasset`. `BP_CameraManager.CameraSettings` references this asset. Runtime consumers read the asset directly; values are not copied into the manager. Validated native class defaults provide a fallback for unassigned native instances or invalid data. Room membership geometry remains per level actor. Doorway camera volumes and per-room preferred pivot rectangles have been removed.

The approved Demo configuration stores `WallInset = 100` cm and `NearbyWarningRange = 300` cm in this Data Asset. The dated execution notes below record earlier prototype tuning.

## Room adjacency framing revision — accepted (2026-11-08)

User requests room-only camera coverage: touching/overlapping room footprints or gaps strictly smaller than WallInset share camera space, regardless of physical walls/doors. Replace per-room preferred pivot rectangles with a global WallInset (initial300cm) in DA_CameraManager; remove authored Doorway dependencies. Retain external edges, 20% hero priority, fixed lens, follow smoothing and foreground/warning behavior. Partial neighbors must release only their shared boundary coverage. Preserve current unrelated and previously accepted work. Primary owns integration/editor/map; architect provides read-only geometry advice.

Current verification: final closed-editor build passed (`Saved/PinWright/builds/0aaaf55990784698b8b4113f2a42eb3a/build.log`). Geometry automation `GirlSavior.Camera.RoomFraming` passed cleanly (`Saved/PinWright/test-runs/2e21fea46bd74c3eba8927231482d7f0/automation.log`), including touching/overlapping rooms, strict gap thresholds, room order, rotations, holes, narrow-room fallback and a mixed rotated overlap/gap. Room-only PIE camera82/0 and aim58/0 checks at4:3 and16:9 pass. Live floor/geometry/inset invalidation checks all pass (`Saved/Stage2/RoomAdjacency.json`). Cold-restart room-only authoring and WallInset300 were verified (`RoomFramingPersistence.json`). The user explicitly confirmed only overlapping side coverage joins; corner-only proximity stays separate.

Corrections during verification: normalized bridge winding; removed redundant contained bridge coverage while retaining actual added polygon coverage (including a partial rotated gap). Earlier failed automation logs remain as evidence. Corrected an independently-yawed test fixture whose original expected point did not have the required exterior clearance. Independent final review found no remaining actionable issue in the correction.

Manual acceptance of the new adjacency rule passed on 2026-11-08: the user confirmed the supplied shared-boundary/exterior-edge route with «Пройдено — работает как нужно». The physical doorway and all wall collision remain; only camera Doorway volumes/native classes and per-room preferred pivot rectangles were removed. GeometryProcessing is a runtime dependency for union/offset operations; packaged build is NotRun.

[Packaged camera verification](../../OpenItems/GS-010-PackagedCamera.md)

Final physical route check without camera Doorway actors: `Saved/Stage2/RoomOnlyAfter.json` passed all19 real-frame samples after the final build. The five live cache/inset checks were repeated successfully. Reviewed actual 4:3 game-view capture `Saved/Screenshots/Stage2_SharedRoomBounds_4x3.png`. Saved WallInset300 after test restoration; final editor readback showed zero unsaved packages and zero lingering Python callbacks before manual handoff.
