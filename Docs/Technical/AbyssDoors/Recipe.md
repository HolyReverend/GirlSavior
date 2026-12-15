# Geometry and reference sheet

Read [GateStates](../../../Arts/Visions/Abyss/Environment/GateStates-v1.png) left to right. A continuous frieze means masonry. A vertical seam, straps, twin diamond bosses and hanging rings mark a closed gate. The open gate reveals the sill and lit floor. Match [Deep Masonry](../../../Arts/Visions/Abyss/Walls/01-DeepMasonry-v1.png) with chunky blocks, a warm bevel against cool recesses and a strong key. Keep the step 44 arch, stone cheeks and solid head. Add a fitted inner frame with stepped feet, narrow jambs and a lintel on both faces. Use dark vertical boards, iron straps and muted bronze accents. Keep the bottom rail strong enough to read when the camera cuts the top.

In `Expeditions/Rooms/GirlSaviorAbyssDoorGeometry.{h,cpp}` build a pure indexed mesh with hard panel edges, bevels and smooth tubular rings. Use one section under 5,000 triangles, 8,000 ceiling per [large arch budget](../../GameDesign/ArtAndPerformance/AssetBudget.md). Use a local stream keyed by layout seed and stable connection text. Choose conventional diamond work often, with occasional [nested arches](../../../Arts/Visions/Abyss/Walls/11-NestedBlindArches-v1.png), [bent courses](../../../Arts/Visions/Abyss/Walls/12-BentStoneCourses-v1.png) or [inverted relief](../../../Arts/Visions/Abyss/Walls/14-InvertedWallBay-v1.png). Vary silhouette details and material engraving independently. Repeat the main motif on both faces. Avoid a false opening, prompt, glowing rune or new interaction.

The [round handle revision](../AbyssWalls/SurfaceAudit.md#round-handles-and-stone-wear) uses 24 steps around the 18 cm loop and six around the 3 cm tube. Share vertices across both closures and point normals radially away from the tube centreline. Use one bronze variation and constant edge weight across the tube. Keep the diamond mount crisp. Shallow straps and ornaments use a single slope to recover triangle budget. [Geometry tests](../../../GirlSavior/Source/GirlSavior/Tests/AbyssDoorGeometryTests.cpp) check both seams, analytic normals and rigid travel while keeping the flat-face checks elsewhere.

## Envelope and vertex contract

Use the [measured standard](../ExpeditionRoomConnections/GeometryAndBlockout.md) in centimetres. Origin at threshold centre on the floor, X normal, Y across, Z up. Fit |X| ≤ 60, |Y| ≤ 200, Z 0–330. Fixed trim stays outside |Y| < 170 below 300. Keep leaves thin (|X| ≤ 20), meeting at Y=0, closing 340 × 300 with solid backing. No extra floor. Keep the visible trim proud of the 40 cm wall faces. Hide sliding edges behind the jamb.

Supply Positions, Indices, Normals, UVs (projected cm), Motion (UV1, absolute lateral distance in cm and signed movement direction −1/+1, zero direction for frame) and Colors (linear R wear key, G bevel, B surface class, A height / 330). Encode B as 0 stone, .25 wood, .5 iron, .75 bronze, 1 recess. [Surface and motion](Surface.md) consume these values. Test triangle orientation, seams, finite channels, cardinality, extrema, motif coverage and repeated seeds.

## Required skills

Use `girlsavior-procedural-objects` and `ue-procedural-generation` for the mesh, `girlsavior-art-direction-and-readability` for the silhouette and `ue-testing-debugging` for buffer checks.
