# Procedural cloth in Unreal

Use this guide for drape, moving fabric and fabric finishes on generated objects. Start with the concept, weight of the fabric, points of support, range of motion and number visible together. Identify what must respond to play and what can repeat. Describe the chosen technique by name when handing it off.

The letters below match the [Win64 cloth study](../../../../Docs/Technical/ClothExperiment.md). It tested motion A–G with the M1 look and materials M0–M5 with motion B. Other combinations are candidates to validate. The lab assets are local examples. Check which production assets exist before reusing them.

## Choose by use

| Fabric and support | First choice | Change course when |
| --- | --- | --- |
| Heavy curtain, stage velvet | B shaped folds with M1. Drive the top from confirmed opening progress and let the hem follow. Add weak C only if air movement is visible. | For interrupted pulls or a heavy settle try E. Use G only for repeatable motion with a reliable mapping from state to pose. Check the opening stays clear at maximum sway. |
| Four-corner canopy, tent canvas | Shape the sag between supports once. Use C with M1, then try subdued M4 for coarse canvas. | D produced a travelling dark pinch. Reduce gusts and check normals and self-intersection before adding subdivisions. |
| Flag or banner | Pin the pole seam, increase freedom towards the fly. Start with C and M1. Try D for exposed flags and M4 for coarse banners. | Use E for lag after gusts, F for a prominent changing silhouette or G for a shared repeating cycle. Preserve the emblem at full bend. |
| Tablecloth, runner | Build B-style corner folds once. Keep the contact area still. Try subtle M4 for linen or M1 for felt. | Add weak C only below the table edge. Check the four corners against the tabletop and legs. Skip idle CPU rebuilds. |
| Cape or cloak | Pin shoulders and clasps. Try E with M1 or M2 for heavy cloth. | Test F if local motion adds readable weight. The study used a stationary mannequin. Check turns, stops, limbs, equipment and body clearance on the moving character before adoption. |
| Silk sash or thin hanging panel | Try C with M3 for satin or M5 for backlit thin cloth. Keep heavy borders less mobile. | Reduce highlights or transmission if the silhouette, trim or a gameplay cue disappears under the Torch. |

## Spend motion where it shows

For an interrupted action, stop the attachment at the confirmed progress. Allow the loose hem to settle only within the approved clearance and timing. Freeze the whole pose if motion would imply continued progress or change a readable opening. Resume from the held pose. Keep interaction and collision decisions with gameplay.

For repeated scenery, share the resting mesh and material instance where possible. Vary phase per copy without rebuilding the mesh. At distance, remove secondary gusts and fine relief first, then test a static drape. Preserve any motion that communicates state.

- **A and B — shape.** A is the simple wave and sag baseline. B adds object-specific tension, gathering, fold curvature and edge lag. Establish a convincing resting silhouette first. Put geometry into the hem and large folds. Keep weave in the finish. Recalculate smooth normals and UV-aligned tangents for changing CPU geometry. Preserve seams and intentional creases.
- **C and D — wind.** Use World Position Offset (WPO) with a continuous freedom mask from zero at attachments and contacts to full at loose edges. C drives the main wave. D adds gusts and smaller waves. Use a shared wind direction and stable seeded phase offsets. Check displaced bounds, shadow movement and lighting. Strong WPO can leave highlights on the resting normals. Reduce displacement or supply normals consistent with the new shape.
- **E and F — response.** E adds a damped spring to the main pose with weak wind on top. F constrains a coarse Verlet grid to the shaped cloth and transfers displacement to the render mesh. The study sampled every fourth vertex on each axis. Start coarse, bound substeps and test slow frames. Neither model supplies body collision. On reset restore the pose and clear stale velocity. Stop settled updates when nothing drives motion.
- **G — vertex animation textures (VAT).** Bake a reusable loop ahead of interaction. Share it only across compatible vertex order, rest shape, space and anchors. Keep a lookup channel separate from fabric UVs. Sample offsets and normals at texel centres per vertex, interpolate normals across triangles and normalize. Interpolating a flattened lookup per pixel caused stripes. Split the column into high and low UV components if precision is insufficient. Verify wrap, fixed vertex tint, per-LOD mapping and the last-to-first frame against F. A fixed clip cannot adapt to an unexpected contact.

## Choose the finish under moving light

Bind [editable material instances](abyss-objects.md#material-bindings) on every section. Preserve the agreed mask channels, grain direction and decorative border. Check both faces when visible.

| Study finish | Use and failure check |
| --- | --- |
| M0 · Gallery velvet | Use the current gallery look as a regression reference. Check dark grooves under the base Torch. |
| M1 · Soft fuzz | First trial for matte heavy cloth and velvet. Keep grazing highlights soft and the trim distinct. |
| M2 · Unreal Cloth shading | Try for dense, softer pile. Compare fold contrast against M1. This shading model adds no motion. |
| M3 · Anisotropic satin | Align the directional highlight with the weave. Increase roughness if highlights clip to white. |
| M4 · Woven tile and wrinkles | Separate fine weave from broader creases. Reduce repeated ridges and vary their strength near tension points. Check shimmer in motion and simplify at play distance. |
| M5 · Two Sided Foliage transmission | Use for thin backlit cloth. Check front and rear light for orange wash and lost borders. |

## Decide from matched evidence

The [study](../../../../Docs/Technical/ClothExperiment.md#results) measured one object at a time on a Ryzen 7 9700X and RTX 5080. Use these figures for initial selection. C/D cost about 0.001–0.002 ms per CPU update with fixed supports, but about 0.24–0.25 ms for the curtain because its opening still rebuilt the mesh. Median CPU updates across objects were about 0.16 ms for B, 0.17 ms for E and 0.30 ms for F. G took about 0.0015 ms to update but 44–78 ms to prepare and 2.57–2.97 MiB per distinct 72-frame clip. Two RGBA16F maps cost 16 bytes × vertices × frames before padding. Count unique clips and LODs.

1. Compare rest, maximum travel, reversal, settling and loop boundaries at matched phases. Test interruption and silent restore for interactive cloth. Inspect the base Torch, backlight and moving isometric view. Check fast hems with gameplay anti-aliasing and motion vectors. FXAA removed trails in the preview only.
2. [Measure separately](validation.md#compare-cost) at representative room density. Hold motion fixed for finishes and finish fixed for motion. Include an identical control and reverse run order. Separate preparation, CPU update, texture memory and whole-scene GPU time. The material GPU spread was smaller than the largest B/M1 control difference. Choose by readability until repeated measurements distinguish costs.
