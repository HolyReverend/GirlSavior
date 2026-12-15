# Step 52 verification procedure

[Plan](ImplementationPlan.md) · [Execution](Execution.md) · [Fixture guidance](../Lessons/FixturesAndEvidence.md) · [Playtest](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md)

## Technical checks

1. Rebuild GirlSaviorEditor Win64 Development. Reopen authored assets read-only in a fresh process. Inspect the saved bindings and original rows. Run focused MusicalPlates and recipe tests, then GirlSavior. automation with isolated storage. Check failures, unfinished tests, warnings and exceptions in both logs and JSON.
2. Resolve Table layouts at budgets for I, II and III. Compare actual selection, same-seed repeats, fallback after removing a candidate from a transient copy, optional workload and frozen rewards. Check rotated footprints, reach and two-way passage. Exercise saved assignment mismatches and silent restoration, repeated installation, cancellation and teardown.
3. Launch rendered PIE from Camp through the Table, then build with GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -OutputRoot GirlSavior/Saved/MusicalPlates52/Package1. Check cooked definitions, audio and catalogs, missing packages and startup logs. Run the same flow in Win64 Development with fresh isolated profiles. Record card, seed, actual level, branch, orientation, tier, resolution, assistance, captures and build identity. Use the fixed Liora controls as a separate regression.

## Player scenarios

- Approach with base Torch, muted at 1280 × 720 or larger. Verify that neither a Show prompt nor the direct action works at the middle of the four contacts. Move to the keyboard, press E there and check that all four signs fit during playback. Walk past, return, then start playback. Watch an entire show and hold a plate across the last note. Require zero credit until a fresh grounded entry. Solve I and III with their original phrases. On III also fail with Triangle at six.
- On II enter Triangle then Star. Compare the gold lift with playback. Wait past the note and confirm all accepted symbols remain raised until a reset. All four glyphs stay intact and go red together. Check the first sigh, the subdued interval and the ignored contact held through recovery. After two seconds, leave the plate and start again. Miss again, request a separate replay, find the gold note at the keyboard’s right end and pin the hint. Verify all three signs immediately at the button, then «2 из 3» and the final Circle. Verify the four notes and first versus later misses separately with sound when available.
- Interrupt both playback and partial input with a live pursuer. Verify blocked use, no stale signal and return to the same sequence after danger. Leave during partial input and repeat. Keep the ordinary path open during every state.
- Compare return and cold Continue at unfinished, solved-closed and claimed checkpoints. Cross an actual checkpoint boundary before collecting a fixture. Compare route, signs, error count, hint, loot and bag. Reject early and repeated claim. Check the moving chest, final lid and removed guide. All four green slabs must persist before and after claim, on a walking revisit and on cold Continue. Check material instances and the required nonempty banks, niche and chest components on fresh and restored runs. Compare left and right highlights on the pipes in a high-resolution capture. Keep staged movement, simulated checks and unaided play distinct.

## Closeout

Capture time to first action, solve or retreat, errors and recovery from an uncoached player separately. Ask for the player's verdict. Keep evidence and reusable saves outside temporary build trees. Apply [cleanup after acceptance](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance) and advance the roadmap only after acceptance.

## Required skills

- `ue-testing-debugging` and `ue-run-tests` for automation and logs.
- `ue-pie-python` and `ue5-performance-packaging` for rendered sessions and packaged builds.
- `girlsavior-visual-review` and `girlsavior-puzzle-design` for player-camera and recovery checks.
