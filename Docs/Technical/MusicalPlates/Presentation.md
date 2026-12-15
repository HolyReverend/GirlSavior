# Instrument, feedback and reward

[Step 52](ImplementationPlan.md) · [Reference views](../../GameDesign/Mechanics/Expeditions/Puzzles/MusicalPlates.md#визуал-и-звук) · [Presentation lessons](../Lessons/PresentationAndSelection.md) · [Chest binding](../AbyssChests/Binding.md)

## Instrument

Extend Expeditions/Puzzles/Presentation/MusicalPuzzleArt.* in the step 47 style. Use the same carved singer, open pipe and key recipes on I, II and III. Build two, three or six stone singers. Give each a brow ridge, eyelids, lips, cheek planes and layered locks. The mouth, cheeks and key move independently of the fixed relief. Use local X along the row, +Y toward the face and +Z up. Keep slot pitch 60 cm, tiles 52 cm wide and the additional 22 cm separation only between the two III banks. Preserve the two-slot I and split III silhouettes. Use run and placement only for cosmetic wear. Verify deterministic geometry, bounds, normals, budget and unsupported inputs. Use the installed puzzle material and existing no-collision, no-navigation setup.

AGirlSaviorMusicalPlate owns its bed, moving slab and strokes. Keep four distinct glyphs, 82 cm contact radius and 35 cm floor tolerance independent of visible motion. AGirlSaviorMusicalPlatesDisplay owns the keys, singers, right-hand hint ornament and entrance sign. Keep fixed meshes installed across steps. Orient the row and glyphs consistently in the fixed projection. Check occlusion at the action point and along the bypass before tuning the local layout. Keep both interaction prompts and the status text in sync with actual input readiness.

| Gameplay event | Required visible state and action |
| --- | --- |
| Approach | Entrance shows chest and tier strokes. No answer or usable cache. Approach the keyboard to see «Показать порядок». The central bypass has no action. |
| Show and gaps | Temporarily frame the four contacts using the normal camera smoothing and hero margins. Raise the active slab by 6 cm, brighten its glyph, double gold trim and local spill. Open the corresponding mouth and lift its key. Ease the slab back through the gap. Ignore contacts. After the last note, return the camera from its displayed position to the current player framing over 1.0 s using smoothstep. Keep movement and plate input available. A new demonstration or camera cut cancels this return. |
| Input | «Повторите порядок» and count, one filled mark per correct entry. Hold each distinct accepted slab up and gold after its note ends. Derive this set from the accepted sequence prefix. A repeated symbol advances another key without dropping its slab. Keep the revealed prefix visible until a reset. Replay starts at one. |
| Miss | Reset count. All four slabs settle together. A 0.5 s red pulse gives way to 1.5 s of dimmed rest. Recess the failed key and darken its progress marker. The first miss inflates the cheeks for about 0.45 s. Later misses only knock. |
| Two misses | A golden note on the right end of the keyboard offers «Показать подсказку». It pins the whole row. A failed key remains distinct from the pinned answer. |
| Threat or departure | Stop playback, clear temporary reactions and input, keep unlocked or pinned hint and mistakes. Block use during pursuit. Replay the same melody. |
| Solved | Complete row, a path to the closed chest and all four plates raised and green. Stop transient spill lights and updates at rest. No more plate input. |
| Claimed | Open lid, no guide or reward icon. Preserve tier, final row and the four green slabs, including on revisit and Continue. |

## Timing and binding

The 15 December player revision supersedes the original immediate retry and literal check and cross marks. [MusicalPlateTiming.h](../../../GirlSavior/Source/GirlSavior/Expeditions/Puzzles/MusicalPlateTiming.h) supplies the common 0.25 s easing duration, 0.5 s pulse and 1.5 s rest. The attempt owns the deadline in game seconds. Keep sampling grounded contact in Recovering. A held key does not count at expiry. Require a new entry from the bypass. Do not pause movement. Decline both Show and Hint during recovery, including direct calls. Departure, threat, rebind or restore clears the transient clock. Only the durable mistake count, hint and solve state survive a checkpoint.

The generated assembly and older map share BindPuzzle. Preserve the two saved action IDs. At bind, derive both volumes from the display transform. The Show box spans the keys at local (0, 88, 90) cm. Its half depth is 85 cm. Place the narrower Hint box at the right ornament, 90 cm above the floor at MusicalHintAnchorCm. The cap and action share that point in display space. Give Hint priority over overlapping Show when unlocked. Pinning retires that action. The centre is reserved for walking and observing the floor. Keep the answer clear of the hero at activation. Silent projection snaps keys and plates to the requested pose, releases timers and skips note and sigh playback. Verify that destroying the controller leaves independently owned plates at rest.

## Materials and silhouette

Both pipe banks use [MusicalPuzzleArt](../../../GirlSavior/Source/GirlSavior/Expeditions/Puzzles/Presentation/MusicalPuzzleArt.cpp). Use shared circumferential vertices, analytical normals for the bore and shaft, separate bevels and a sharp planar lip. Keep the banks independently bounded by the section budget. The double instrument submits two sections. Check each pipe wall and seam on every tier.

[AuthorMusicalMaterials52.py](../../../GirlSavior/Tests/AuthorMusicalMaterials52.py) creates missing MI_MusicalPlatesSurface and MI_MusicalPlatesCue assets under /Game/Art/Materials/Expeditions/Puzzles with `-WriteMusicalMaterials52`. A run without this switch only checks the assignments and parameters. Keep existing instance overrides. Surface sections use the shared stone instance with stable primitive seed. Bind cue MIDs to the cue instance and reuse them. [VerifyMusicalBindings52.py](../../../GirlSavior/Tests/VerifyMusicalBindings52.py) checks loaded defaults and placed actors on the side map. Check the actual runtime slots in the rendered witness. The separate chest uses MI_AbyssChest.

## Reward

Keep TryUnlockPuzzleCache as the solve gate. Use the shared step 46 chest and reuse the step 51 niche where it fits. Project the path from the final plate along the floor to the cache foot, outside both footprints. Move the closed reward forward from its recess on a short eased slide, with a fixed final transform. Stop the transient update after the reveal. Gate use until the visible cache is ready, including direct route calls. Never move a saved anchor cumulatively. Only TryOpenCache delivers the recorded awards. Refresh the guide and entrance on claim.

Route refresh and ApplyCheckpoint must project state from the admitted puzzle and loot. Restore an unfinished attempt to AwaitShow, with saved errors and hint. Restore solved or spent at the final pose without playing the slide, audio or first-error reaction. Preserve identity, order, assignment and loot validation. On rebind, cancellation or EndPlay release playback and timers, clear temporary poses and avoid retaining another room. No permanent tick for idle instruments.

## Required skills

- `girlsavior-procedural-objects` and `girlsavior-visual-review` for the kit, silhouettes and in-game comparison.
- `ue-actor-component-architecture` and `ue-cpp-foundations` for transient geometry, movement and cleanup.
- `ue-lighting-and-lumen` and `girlsavior-art-direction-and-readability` for the local niche light and the contrast of the dark inlay under the Torch.
- `girlsavior-puzzle-design` and `ue-testing-debugging` for state transitions and muted verification.
