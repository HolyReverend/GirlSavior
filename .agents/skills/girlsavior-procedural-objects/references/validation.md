# Validation and measurements

Select checks for the changed behaviour and the intended target. For a read-only review, distinguish existing evidence from checks still needed. For a revision, preserve the original recipe, build identity and views before editing.

## Test the object

- **Geometry.** Exercise minimum, typical and maximum settings, transformed parents and the densest variants. Check [mesh buffers](mesh-buffers.md), bounds, clearance and seams. Test defining features separately on each side. A valid mesh can still lack a handle, arch or clue.
- **Variation.** Regenerate the same seed and compare buffers and finish inputs. Change the cosmetic seed with gameplay fixed. Expect different wear and secondary motifs, stable identity, clues and interaction. Check all consumers of a modified shared part.
- **Reuse.** Check [material instances](abyss-objects.md#material-bindings) on every visible part, including after reuse. Override one secondary slot in a test. Verify repair without unnecessary component replacement. Exercise invalid input, replacement while hidden, teardown during motion and re-entry. Check for duplicate components, stale updates and lost fallback visuals.
- **Motion.** Check endpoints, intermediate travel and interruption. Follow hardware, marks and glints across the sweep. Inspect clearance and contact at the pivot. Verify traces and navigation on the physical proxy through relevant states.
- **Gameplay.** Enter through the actual player path. Check blocked, available, accepted, repeated and restored states as applicable. Compare the saved identity, pose, cue and outcome after a cold Continue. A silent restore should leave one-shot effects and rewards dormant.

## Inspect and repeat

Specify the revision, seed, camera, lighting, states and output paths with each capture request. Wait for shader readiness in the capture tool. Inspect the images themselves. Reject an editor-only viewport, fallback grid, clipped result or mismatched comparison. Label forced poses, controlled AI and alternate cameras.

Start with the concept and the player's question. Check silhouette, value, signs and feedback at play distance, including HUD and character overlap. Inspect approach, action peak and settled state. Use the [second pass](surface-detail.md#second-pass-under-the-torch) for the surfaces most likely to hide defects. After a fix, repeat the affected view, neighbouring parts and the normal gameplay view. A studio preview supports shape and shading conclusions. For a playable object, confirm the result in play.

For cooked changes, reopen saved assets and check the actual packaged target for missing references, incorrect slots and shader fallback. Rebuild the Editor before cooking changed native asset references. See [saved asset lessons](../../../../Docs/Technical/Lessons/CodeAndSavedAssets.md#moving-c-ownership-while-preserving-saved-assets).

## Compare cost

Use this method when comparing performance or assessing production cost. Follow the [asset budget](../../../../Docs/GameDesign/ArtAndPerformance/AssetBudget.md) and [performance criteria](../../../../Docs/Technical/GraphicsPerformanceAcceptance.md).

1. Match the hardware, build configuration, renderer, resolution, screen percentage, lighting, camera, object count, seeds and poses. Confirm the measuring code runs in the intended target and emits the expected samples before starting the series. Editor-only test code can be absent from Game.
2. Warm each view, alternate baseline and revised builds, and separate screenshot runs from timing. Record run and frame counts. Compare individual states and the combined result. A held halfway pose measures rendering at that pose. Measure actual motion separately if it matters.
3. Report triangles, vertices, sections and installed buffer bytes per family and in total. Separate CPU mesh construction from installation including registration. Keep process working set, GPU memory and cooked file size distinct. Mark unmeasured categories explicitly.
4. Report mean frame interval, p95, GPU and game thread times, and run-to-run spread. Label whole-scene measurements. Avoid attributing a small change to one prop when the runs overlap. Check the [reward chest comparison](../../../../Docs/Technical/AbyssChests/SurfaceAudit.md#performance) for a worked example.

## Evidence to return

Include changed paths, recipe parameters, reproduction and cleanup steps. For each affected criterion give the expected result, observed result, build and capture or test path. Identify the defect, correction and matching recheck. Keep missing evidence, failures and remaining player judgements explicit. Preserve comparison evidence separately from disposable build outputs.
