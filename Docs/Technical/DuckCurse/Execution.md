# Step 67 · Duck Curse I

17 December 2026. Implemented from 88602abe. Player accepted the final revision. Broader playtests remain in [GS-041](../../OpenItems/GS-041-ExpeditionTrapsPlaytest.md). The primary integrated gameplay, audio, claims and saves. The procedural artist built and reviewed the visual recipe. Separate workers covered the hero, layout and Development witness. QA ran rendered PIE. All campaign fixtures use separate test profiles.

## Play

Manual previews were removed after acceptance. To recreate them, build Win64 Development, regenerate the Timing and Ready profiles and run [PrepareDuck67Preview.ps1](../../../GirlSavior/Tests/PrepareDuck67Preview.ps1) with the matching labels.

- [Design and art](../../GameDesign/Mechanics/Expeditions/Traps/DuckCurse.md) · [Trap](../../../GirlSavior/Source/GirlSavior/Expeditions/Traps/GirlSaviorDuckCurse.cpp) · [Mesh](../../../GirlSavior/Source/GirlSavior/Expeditions/Traps/DuckVisualRecipe.cpp) · [Shader authoring](../../../GirlSavior/Tests/AuthorDuckVisual67.py)
- The assembly accepts a quiet 24 m straight room with two distinct directed thresholds and compatible neighbors. The seal is 155 cm in radius and centered 220 cm behind the room center on the local travel axis. Only the pillar blocks movement. The straight approach, bypass and trial turn with the fitted openings. The tier has no authored wave or mixed roster.
- Normal walking gets ×1.25 for 2.5 game seconds. Fire loses its held series and keeps its deadline. Recovery briefly leaves the weapon without the slash when ready, following the user's no-text direction. The same pawn, capsule, dash, defenses, projectiles and support remain in play. A grounded segment can hit the seal even if both sampled endpoints fall outside it. Flight, teleports and implausible displacements do not sweep a trial.
- Trial progress requires start, activation and finish. A dry crossing fails. Partial progress restarts on Continue. The repeatable clock uses the existing side-content remaining time independently of permanent completion and claim state. Room exit clears it before the next entry checkpoint. Continue refreshes the world-space pose after teleport, even while paused.
- Seeded relief, socket spacing, stone courses, feather details and UV-based wear use cosmetic inputs. The first lit pass lost the badge to the base Torch. The dedicated material bounds local brightness and uses normals for relief. The global light remains unchanged. [Before](../../../GirlSavior/Saved/Step67Evidence/PIE67B/Captures/67Transformed.png) · [After](../../../GirlSavior/Saved/Step67Evidence/PIE67D/Captures/67Transformed.png) · [Lesson](../Lessons/PresentationAndSelection.md#timed-signs-on-a-moving-hero)

## Reproduction and checks

Use UE 5.9. Run [catalog authoring](../../../GirlSavior/Tests/AuthorDuckCurse.py) with GS_RETURN_MODE Save then Verify in the Python commandlet. Seven changed, zero on reopen. Run the shader commandlet with -AllowCommandletRendering -RenderOffscreen -WriteDuckVisual67 then reopen without the write switch. [Catalog readback](../../../GirlSavior/Saved/DuckCatalogVerify.log) · [Material readback](../../../GirlSavior/Saved/DuckMatDVerify.log)

[RunPassage61.ps1](../../../GirlSavior/Tests/RunPassage61.ps1) takes -Step62 -Duck67 -Case Borderland -FloorLevel 6 -Seed 18 for the marked trial and -Case Hunt -FloorLevel 1 -Seed 9 for the plain seal. Supply a fresh -Label and -DuckState, then either -PIE or -PackagedExe with -FromMenu. Use -SourceLabel for a copied save. Each run enters via the physical door and galleries or Continue. The witness stages the pawn at the trap after admission. The timed comparison uses the same start and cover with walking input and intermediate dry waypoints. The two rendered fixtures had yaw 90°. Automation exercises all four straight directions.

| Evidence | Observed |
| --- | --- |
| [PIE67TimingD](../../../GirlSavior/Saved/Step67Evidence/PIE67TimingD/Walk.log) · [TimingD](../../../GirlSavior/Saved/Step67Evidence/TimingD/Walk.log) | Hunt, plain. PIE at 60 FPS measured 2.134 s dry and 1.267 s short. Win64 Development capped at 120 measured 2.102 s and 1.258 s with 1.292 s left. Landing, airborne suppression, dash continuity, cooldown and exit while transformed passed. |
| [PIE67D muted](../../../GirlSavior/Saved/Step67Evidence/PIE67D/Walk.log) · [OpenedD](../../../GirlSavior/Saved/Step67Evidence/OpenedD/Walk.log) | Borderland, marked. Two-way dry bypass, held fire, recovery, new press, repeat trigger, finish after expiry and one award. Positive shot checks run in Win64 because the PIE viewport can lose focus. |
| [ReadyResumeD](../../../GirlSavior/Saved/Step67Evidence/ReadyResumeD/Walk.log) · [ClosedResumeD](../../../GirlSavior/Saved/Step67Evidence/ClosedResumeD/Walk.log) · [OpenedResumeD](../../../GirlSavior/Saved/Step67Evidence/OpenedResumeD/Walk.log) | Win64 Continue restored the trial state, loot and exact bag before finish, after finish and after claim. |
| [ActiveC](../../../GirlSavior/Saved/Step67Evidence/ActiveC/Walk.log) · [ActiveResumeD](../../../GirlSavior/Saved/Step67Evidence/ActiveResumeD/Walk.log) | Win64 restored the previous build's exact 1.1400 s on pause and the visible form at resume. Direct PIE boot bypassed Main Menu and could not load an active expedition through the Camp fixture. The menu path was exercised in Win64. |

## Final pass E

The previous outline sat below raised inlays. Only the footprint geometry and its test changed after D. Its outer edge stays at capsule radius and its two strokes clear the full marker pulse. [Editor build](../../../GirlSavior/Saved/DuckBuildE.log) and [Win64 Development](../../../GirlSavior/Saved/DuckPackageE.log) succeeded. [Full Automation](../../../GirlSavior/Saved/DuckTestsE/index.json) returned 299 clean, 24 with warnings, zero failed and zero skipped. All four Duck Curse tests were clean. Two startup Condition failed lines precede discovery as in Step 66. [Log](../../../GirlSavior/Saved/DuckTestsE.log)

[OpenedE](../../../GirlSavior/Saved/Step67Evidence/OpenedE/Walk.log) repeated the trial, actual shot interruption and one claim. [ActiveResumeE](../../../GirlSavior/Saved/Step67Evidence/ActiveResumeE/Walk.log) restored 1.1400 s and the same bag. Both ran at the verified 120 FPS cap. [Transformation](../../../GirlSavior/Saved/Step67Evidence/OpenedE/Captures/67Transformed.png) · [Denied shot](../../../GirlSavior/Saved/Step67Evidence/OpenedE/Captures/67Blocked.png) · [Resume](../../../GirlSavior/Saved/Step67Evidence/ActiveResumeE/Captures/67Restored.png). The [manual start smoke check](../../../GirlSavior/Saved/Step67Evidence/SmokeE.log) used the same preview flags and a separate copy of the banks offscreen. The probe released control at the seal and the check process was stopped. The profiles were retained until acceptance.

Human checks remain for uncoached choices, timing perception, listening and readability under pursuit. The ordinary prototype body appears as a capsule. The existing Torch can wash out its top and the chest. The existing dash blur affects the silhouette in motion. No matched GPU measurement or Shipping build.

## Movement-facing revision

The duck turns toward planar velocity, including a ground dash. It keeps its last heading while stopped. A stationary first pose uses the seal's travel axis. Pawn aim remains independent. The combat presenter hides the held weapon on transformation and reapplies the current slot on recovery. Rebinding and switching slots use the same visibility rule.

[Automation F](../../../GirlSavior/Saved/DuckTestsF/index.json) passed all 323 tests, 24 with warnings. [DuckCurseVisuals](../../../GirlSavior/Saved/DuckTestsF.log) checks motion and stationary aim changes. Seeds 41 and 95 both produced 3,088 model triangles, including 1,888 for the body with hair and satchel, 720 for both wings and 480 for both legs. Ground geometry, indicators and loose feathers are separate.

[Editor G](../../../GirlSavior/Saved/DuckBuildG.log) and [Win64 G](../../../GirlSavior/Saved/DuckPackageG.log) include the additional mounted-mesh assertion. [OpenedG](../../../GirlSavior/Saved/Step67Evidence/OpenedG/Walk.log) and [ResumeG](../../../GirlSavior/Saved/Step67Evidence/ResumeG/Walk.log) verified hidden weapon during transformation and active Continue, and visible weapon on recovery. Both preview starts passed and the launcher targeted PackageG.

## Transformation cloud · H

Six reusable scalloped meshes cover each live form change, separate and shrink over 0.41 s. The existing sound cue includes a soft filtered pop. Physical room exit ends gameplay immediately and lets the cloud finish. Silent restore skips it. [Four focused tests](../../../GirlSavior/Saved/DuckTestsH/index.json) and Win64 Development [trial](../../../GirlSavior/Saved/Step67Evidence/OpenedH/Walk.log), [exit](../../../GirlSavior/Saved/Step67Evidence/TimingH/Walk.log) and [Continue](../../../GirlSavior/Saved/Step67Evidence/ResumeH/Walk.log) passed. Inspect 67DuckPoof, 67DuckDrift, 67HeroPoof and 67HeroDrift in [captures](../../../GirlSavior/Saved/Step67Evidence/OpenedH/Captures). The Torch highlights the upper edge on recovery. Preview shortcuts used PackageH.

## Player acceptance and cleanup

On 17 December 2026 the player accepted [step 67](../Roadmap/PlayableBaseline.md#step-67) after the two transformation clouds. Removed and verified the absence of Saved/Duck67 and Saved/Seamless67, including builds C–H, the failed F attempt, cook and staging data, preview shortcuts, 27 isolated profiles and 72 test saves. Removed 17 temporary files. Preserved [build hashes](../../../GirlSavior/Saved/Step67Evidence/Step67Builds.csv), [counts](../../../GirlSavior/Saved/Step67Evidence/Step67Cleanup.txt), logs, tests and captures. The player campaign was untouched.
