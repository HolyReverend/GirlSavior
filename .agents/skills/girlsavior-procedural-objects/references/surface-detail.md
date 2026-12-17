# Detail at isometric scale

Start with the gameplay view and any detail the user identified. Keep the existing triangle and section budget for the first comparison. Check geometry for a broken outline, normals and material masks for a broken highlight, and surface relief for a flat engraving. Isolate one cause at a time.

## Shape and highlights

| What the player sees | Technique | How to apply it |
| --- | --- | --- |
| A flat metal panel looks inflated beside its bevel | **Weighted normals** | Average incident unit face normals within each smooth region using face area and corner angle as weights, then normalize. Let the broad plane dominate. Split intentional creases. Check the flat centre and narrow bevel as the Torch passes. |
| Light jumps between facets on a rounded shaft or vase | **Analytical normals** | Derive the surface normal from the generating profile and its tangent. For a turned Hermite profile include the radius slope. Match duplicate normals across UV seams. Keep caps separate where the lip is sharp. Check the opening and highlight at both ends. |
| A tight curl looks angular while straight runs waste rings | **Adaptive curve sampling** | Reserve endpoints, attachments and profile extrema. Allocate remaining segments to spans with the largest chord deviation or tangent change. Check inside S-bends as well as the midpoint. Sample once at generation and test the tightest allowed bend. |
| A handle, lace or curl looks like uniform wire | **Variable-radius tubes** | Vary section radius along arc length. Thicken the mount or taper the tip using the same rings. Carry a stable frame through bends and account for taper in the normals. Check closed seams, pinching and self-intersection. |
| Repeated handmade pieces look identical | **Controlled asymmetry** | Use the stable part seed for small, coherent changes to plank widths, rivet spacing or a ceramic rim. Keep paired joints aligned and the total span fixed. Check extreme seeds for gaps, collisions and accidental clue shapes. |

## Wear and contact

Record which channels the generator writes and the shader reads before adding masks. The [chest shader](../../../../GirlSavior/Tests/AbyssChest.ush) uses green for edges, while [puzzle surfaces](../../../../GirlSavior/Tests/AbyssPuzzleSurface.ush) use vertex alpha to select a finish. Preserve these meanings. Use available channels or local shape coordinates. A vertex mask needs enough samples to resolve its boundary.

- **Curvature masks.** Tag convex rims and concave grooves directly when building the profile or bevel. For arbitrary surfaces estimate signed bends from adjacent geometric faces before smoothing or splitting UV seams. Exclude flat triangulation edges. Break up the masks with seeded variation so raised edges wear unevenly and recesses collect dirt. Keep the clue area protected.
- **Contact darkening.** Add a narrow, soft shadow at fixed joins such as a rivet against its strap. Limit it to the contact region and check it alongside scene shadows. Open the lid or lift the foot fully. If a dark imprint stays behind, remove it or drive it from the real contact state.
- **Roughness variation.** Reuse wear and dirt masks to polish handled areas and soften reflections in dusty recesses. Keep metallic response and tint independently adjustable through the existing material instance. Check that the highlight moves across a worn grip without washing out its mark.

## Relief and symbols

**Procedural bump mapping** suits shallow pits, grain and punched metal. Derive a small height signal from existing masks. Perturb the smooth shading normal in a consistent surface basis, filtering fine detail as it shrinks on screen. The [floor shader](../../../../GirlSavior/Tests/AbyssFloor.ush) reconstructs slopes on a horizontal plane. For a turning key or lid, use the actual surface orientation and respect the material's normal space. Verify that the [material authoring graph](../../../../GirlSavior/Tests/AuthorPuzzleSurface.py) routes the result to Normal. Check a rotated copy, a moving part and grazing light for inverted relief, seams and shimmer. Keep deep cutouts and silhouette changes in the mesh.

**Signed distance fields (SDF)** suit geometric seals, footprints and plate glyphs. Define distance to the outline in local coordinates. Reuse it for the fill, contrasting border, shallow incision and active glow as needed. Smooth the threshold using the screen-space width of the distance value, as in the chest markings. Keep the shape recognizable with glow off and under close Torch glare. The same sign on a lock and a tablet should use the same shape definition.

## Second pass under the Torch

The [gate and masonry follow-up](../../../../Docs/Technical/AbyssWalls/SurfaceAudit.md#round-handles-and-stone-wear) exposed two defects that survived the first room review. A small silhouette error can still produce a conspicuous jump in a highlight. A plausible worn surface can reveal the noise grid when lit from the side.

1. Pick a detail the player expects to be round, a broad worn face or the area marked in a screenshot. Save a gameplay view and a closer rendered view before editing. Move the base Torch from one side to the other with the camera fixed. Watch the transition and capture both ends. Include grazing light on the stone or metal.
2. Compare the same seed, part, pose, exposure, camera transform, field of view and light positions after the change. Verify the saved images show the intended game area. PIE can capture a different editor window or crop at the same reported viewport size. Match the actual framing and pixel dimensions before using a slider. Recapture mismatches.
3. Check both sides of mirrored parts, the middle of any movement and the neighbouring trim. Return to play distance and move past the object. Look for flicker, a crawling pattern, lost contrast or a new seam. Record which views passed and which remain untested.

### A round part still looks faceted

- Inspect the loop outline, inner opening and cross-section independently. Spend segments where the contour visibly turns. For a round bar, sweep a circular profile and point each normal away from the tube centreline. Keep a crisp mount where the concept has one. The [door recipe](../../../../Docs/Technical/AbyssDoors/Recipe.md) illustrates one sampling choice.
- On very dark polished stone, colored contours can appear when subtle wear pushes RGB channels across different storage thresholds. Compare a fixed close view under two Torch positions. Try a shared wear step with stable channel offsets and filtered grain anchored to the stone. Recheck the same views and the gameplay camera for hue patches, lost contrast and shimmer. [Slippery Floor comparison](../../../../Docs/Technical/SlipperyFloor/Execution.md#final-visual-check)
- If the highlight still breaks into bands, temporarily isolate the finish with uniform colour and roughness and zero relief. If the break persists, check normals at both the loop closure and the profile closure. Share vertices where attributes agree. Across necessary UV splits match normals and check the tangent frame for normal mapping. If the break disappears, inspect per-face tint, edge masks, roughness and UV projection. A continuous piece of metal should carry continuous wear across facets.
- Scope geometry tests to the surface type. Check radial normals, outward winding, closed seams and consistent masks on tubes. Preserve flat-face alignment tests on panels and sharp trim. [Gate tests](../../../../GirlSavior/Source/GirlSavior/Tests/AbyssDoorGeometryTests.cpp)

### Wear looks blocky or stamped

Inspect the same patch at native resolution and a closer camera distance. If rectangles stay attached to the surface and grow with it, inspect the wear mask before increasing texture resolution. If the defect follows screen pixels or flickers at distance, check filtering and projected feature size.

For aligned patches, rotate grain relative to the broad wash, gently warp the stroke coordinates and break up the boundary with finer noise **before** thresholding. For rows of identical pits, vary centre, radius and aspect within each seeded cell. Filter small edges and fade fine grain by pixel footprint. Preserve broad clean areas and check the result under side light. [Wall example](../../../../Docs/Technical/AbyssWalls/Surface.md#wear-at-close-range)

## Decide what to keep

If a rounded focal part needs more samples, try a single slope on shallow trim in place of a stepped bevel. Recheck the trim in profile, in motion and under the same light. Compare vertices and triangles separately for the matched object and for the most expensive variants. A shared tube can use fewer vertices even at the same triangle count. Keep earlier timing and memory results labelled with the revision that produced them.

Compare one change at a time at the same visible count. Keep detail that improves play or an explicitly requested close view. Check build time and sections for geometry changes. For shader changes, inspect material statistics and compare GPU time at representative coverage, including simultaneous active signs. Fading detail may still execute its calculations. Reuse a computed mask before adding noise or extra passes. Record unmeasured cost as open under the [project performance criteria](../../../../Docs/Technical/GraphicsPerformanceAcceptance.md).
