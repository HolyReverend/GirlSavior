# Musical Plates · procedural object audit

[Step 52](ImplementationPlan.md) · [Player revision](Execution.md#keyboard-interaction-and-held-colours) · [Procedural object workflow](../../../.agents/skills/girlsavior-procedural-objects/SKILL.md) · [Surface checks](../../../.agents/skills/girlsavior-procedural-objects/references/surface-detail.md) · [Bindings and cost](../../../.agents/skills/girlsavior-procedural-objects/references/abyss-objects.md)

## Scope and design

The 15 December 2026 review covers the musical instrument, all four contact plates, their signs and light, the two actions, entrance marker, reward guide, niche and shared puzzle chest. The confirmed action is “Показать порядок” at the keyboard. “Показать подсказку” is a separate action after two mistakes. The fixed map and generated room must both bind these controls to the instrument. Retain the saved source IDs and the original slot assignment for Continue.

Compare [Deep Masonry](../../../Arts/Visions/Abyss/Walls/01-DeepMasonry-v1.png), the [Torch hall](../../../Arts/Visions/Abyss/FirstEncounter/AbyssHallFirstEncounter-Chibi-TorchOnly-v1.png) and the [three concepts](../../GameDesign/Mechanics/Expeditions/Puzzles/MusicalPlates.md#визуал-и-звук). Preserve a low dark stone keyboard, separate open brass pipes, raised glyphs, the count of singers and the III phrase break. Review the complete room from the central bypass and both sides of the keyboard. Check readability with muted audio and at the smallest captured view. The camera may favour the floor during playback while preserving the player's movement, fixed orientation, field of view and edge margins.

## Construction and surface checks

- The fixed banks and slabs are runtime procedural meshes. Local X runs along the keys and Z is up. Use shared keyed instances for glyphs and face inlays. Only the slab, inlays, key poses, highlight and light transforms change during play. The chest retains its existing body, hinged lid and single loot transaction.
- Preserve the hard planes of the carved masks and chipped octagonal trim. On lathed metal check the slope, inward and outward normals, flat rim, bevels and the closing edge. The first version emitted independent flat triangles on the pipes. Winding tests passed because each corner agreed with its own face. The new [recipe tests](../../../GirlSavior/Source/GirlSavior/Tests/PuzzleVisualRecipeTests.cpp) check the actual radial directions and shared seam indices for every pipe. Check each III bank separately against the 5,000-triangle section limit and report their combined cost.
- Stable run, anchor, part and bank keys control wear, collar height and face variation. The lit surface reads centimetre UVs, the primitive seed and vertex colour. Alpha selects the finish. Keep this selector discrete. Compare repeated seeds and changed seeds without moving contact centres or changing glyphs. The same opaque puzzle surface supplies dirt, rub, tooling and pits. The existing relief carries the contour. No new texture, translucent overlay or displacement pass is needed.
- The [material script](../../../GirlSavior/Tests/AuthorMusicalMaterials52.py) creates missing editable instances only. Fixed surfaces use MI_MusicalPlatesSurface under M_AbyssPuzzleSurface. Signal slots use MI_MusicalPlatesCue under M_ExpeditionHearthWard. Each animated group owns its MID. The rim and its double inlay intentionally share tint. Visible chest parts use MI_AbyssChest. Keep the two musical instances in the always-cooked puzzle folder. Read back their parents and the seed and tint parameters.
- Check [the saved map and defaults](../../../GirlSavior/Tests/VerifyMusicalBindings52.py), then verify the installed meshes again at initial binding, after claim and on Continue. Construction, BeginPlay and silent projection reconcile older display overrides. Require a live nonempty bank per phrase, each plate bed and slab, the niche and both chest pieces. Check mesh collision, navigation and both separate action boxes. A hidden or fallback actor alone is insufficient evidence.

## Actions and lifecycle

Use the [state table](Presentation.md#instrument). Reject interaction from the centre. Verify initial Show, replay, disabled controls, timed recovery, the right-hand hint and repeated symbols. Each accepted physical sign remains gold and raised during that attempt. On successful unlock all four settle green. Opening the chest retires the guide and keeps the solved pose. Recover both solved and claimed states without playing an animation or sound. Check that the plate motion and temporary lights stop and that destroying the controller resets independently owned slabs. The camera holds weak references to the owner and viewer. A different actor cannot dismiss the active demonstration.

## Measurements and remaining checks

[Editor21 geometry tests](../../../GirlSavior/Saved/MusicalPlates52/Suite21.log) built and validated each bank 24 times. Times measure CPU recipe and validation only. There is one section per bank. The last three columns count the complete procedural puzzle and every audited mesh component in the [Package8 runs](../../../GirlSavior/Saved/MusicalPlates52/QA/Organ8-Matrix.json). The separate reward chest adds 1,724 triangles to the procedural total.

| Tier | Bank triangles | Bank vertices | Mean per bank (ms) | Puzzle triangles | Sections | Mesh components |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| I | 3,096 | 5,499 | 0.172 | 6,484 | 10 | 55 |
| II | 4,476 | 7,853 | 0.210 | 7,864 | 10 | 55 |
| III | 3,708 + 4,060 | 7,011 + 7,435 | 0.214 + 0.248 | 12,180 | 11 | 56 |

III uses 7,768 triangles across two banks. Each stays below the section cap. The moving slab uses 496 triangles. Cosmetic meshes cook no collision. The plate animation stops at rest, including [a physical return](../../../GirlSavior/Saved/MusicalPlates52/QA/Organ-Win64-SideII/Timeline.txt).

Compared the [first III instrument](../../../GirlSavior/Saved/MusicalPlates52/QA/Organ8-Win64-FullIII-Regular/Captures/00-Centre.png) and [second III instrument](../../../GirlSavior/Saved/MusicalPlates52/QA/Organ8-FrameTimesIII/Captures/00-Centre.png) at the same camera, layout seed 1 and yaw 90°. The run IDs begin with 8F1AA161 and EB9D6555. The distribution of gold flecks and small mask cuts changes while the split, openings, key pitch and contact positions remain stable. Both runs completed the same six entries.

The [900-frame CSV](../../../GirlSavior/Saved/MusicalPlates52/QA/Organ8-FrameTimesIII/User/Saved/Profiling/CSV/) covers a separate [successful III run](../../../GirlSavior/Saved/MusicalPlates52/QA/Organ8-FrameTimesIII/Verdict.json). Use data rows 160–359 inclusive, between the Show and first correct screenshots in the [timeline](../../../GirlSavior/Saved/MusicalPlates52/QA/Organ8-FrameTimesIII/Game.log). This sample excludes travel and screenshot writes. Win64 Development used D3D11, offscreen 1280 × 720, a 60 FPS cap, Ryzen 7 9700X and RTX 5080. Whole-frame median was 16.67 ms, mean 21.00 ms and p95 29.39 ms. Mean game thread was 1.98 ms, render thread 4.57 ms and GPU 20.91 ms. Mean RHI draw calls were 369. Timings overlap. The run did not sustain 60 FPS. It measures the entire scene and does not isolate a cost difference caused by the instrument.

Recheck GPU cost on target hardware and compare several populated rooms before accepting performance. No editor Undo experiment or independent first-time player test was performed. At the keyboard the hero can cover a central face and the Torch can wash out the nearest pale stone. The camera brings all four floor symbols into view during playback. The separate hint button leaves the pinned row clear.

## Required skills

- `girlsavior-procedural-objects`, `girlsavior-art-direction-and-readability` and `girlsavior-visual-review` for geometry, finishes, the complete camera view and the close Torch pass.
- `girlsavior-puzzle-design` and `girlsavior-game-feel-and-juice` for state, overlap and response.
- `ue-actor-component-architecture`, `ue-gameplay-cameras`, `ue-lighting-and-lumen` and `ue-testing-debugging` for runtime ownership, camera focus, local lighting and automated inspection.
- `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for automation, rendered evidence and cooked runs.
