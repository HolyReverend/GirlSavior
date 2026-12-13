# Local side recipe

[Plan](ImplementationPlan.md) · [Plates 01, 11–14](../../../Arts/Visions/Abyss/Walls/PromptsAndReferences.md) · [Asset budgets](../../GameDesign/ArtAndPerformance/AssetBudget.md)

Implement a pure builder in Expeditions/Rooms/GirlSaviorAbyssWallGeometry.h and .cpp. Construct one side centred on the outer edge, local X along the wall, Y into the room, Z above the finished floor. Reserve corners once, close exposed top and returns, and keep every vertex inside the 40 cm perimeter strip. Fit spans of 1200, 1800 and 2400 cm. No vertex or bevel may enter the 340 × 300 cm clear rectangle or either 400 cm landing. Spring the true arch at 300 cm. Open the full semicircle for a free link. Fifteen chords at a radius of 170 cm leave about 469 cm clear at the centre. On gate links only, recess solid stone over the rectangular leaf to seal its head. Keep the blind arch smaller with a raised sill, solid back and continuous frieze. Match paired ends without doubled surface planes.

Use broad staggered ashlar, recessed pointing, worn light-catching edges, a low projecting plinth, squared piers with foot, impost and cap, radial arch stones, keystone and a restrained broken band of geometric relief. Keep the stone intact. A seeded occasional compatible bay receives one major motif. Reproduce the three receding offset arches with high seat, three masonry courses turning upward, a bench continuing vertically with brackets, or an inverted arch with upside-down seat. Avoid isolated pointers, luminous glyphs and rubble. Leave quiet intervals and keep motifs clear of true sockets. Use a stable cosmetic hash of layout seed, room identity, local side and element, independent of global RNG and UObject indices.

Supply indexed triangles with outward normals, face coordinates in cm and [vertex masks](Surface.md). Bound subdivisions by silhouette at play distance. Aim for 0.3–1.5k triangles per wall module with a 3k ceiling, and 2–5k per major arch with an 8k ceiling. Measure combined side counts including piers and bays. Validate finite, nondegenerate faces and indices before publication.

## Required skills

Use `girlsavior-procedural-objects` and `ue-procedural-generation` for the mesh recipe and `girlsavior-art-direction-and-readability` for proportion and motifs.
