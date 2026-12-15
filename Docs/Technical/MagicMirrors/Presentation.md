# Magic Mirrors · presentation

[Plan](ImplementationPlan.md) · [I](../../../Arts/Visions/Abyss/Puzzles/MagicMirrors-01-v1.png) · [II](../../../Arts/Visions/Abyss/Puzzles/MagicMirrors-02-v1.png) · [III](../../../Arts/Visions/Abyss/Puzzles/MagicMirrors-03-v1.png) · [Deep Masonry](../../../Arts/Visions/Abyss/Walls/01-DeepMasonry-v1.png) · [Torch](../../../Arts/Visions/Abyss/FirstEncounter/AbyssHallFirstEncounter-Chibi-TorchOnly-v1.png)

## Geometry and shading

Use the step 47 FMesh tools in Expeditions/Puzzles/Presentation. Build the standing oval, dark stepped foot, curved bronze yoke, trunnions and two polished faces about a vertical local pivot. Keep a fixed base and a moving pointer over broad notches. Aim the beam at the glass centre around 100 cm high. Match the concept's warm faceted source, sun socket and straw dummy, patterned urn and dull plate. Use raised plinths in place of a change to the walkable slab. Keep collision and navigation off the art.

Sample cubic Hermite profiles for curved parts, smooth shared contour normals and split sharp chips. Spend triangles on the silhouette. Target 0.8–3k triangles per node with a 5k review threshold. Derive separate cosmetic streams from launch seed, room and part. Cut asymmetric rim chips, vary relief bands and combine projected grime, scratches, small pits and geometric tooling in the material. Protect marks and contacts.

Create editable MI assets under /Game/Art/Materials/Expeditions/Puzzles via an editor Python commandlet. Reuse shared master graphs where suitable. For glass use low roughness, a moving highlight, grazing edge and an inexpensive impression of arched stonework behind the silver. The implemented shader uses a view-dependent analytic arcade. The installed MI_MirrorSilver controls its strength through Polish. MI_MirrorBeam receives the world axis, sign tint and focus. A 16-sided tube keeps an 8 cm radius on a good leg and widens from 8 to 47 cm on a miss. Fade legs over 125 ms and rotate the rigid frame over 235 ms. The latch rings and chest move over 850 ms. The inlaid sign backing remains dark under the Torch. No scene capture. Every section uses an instance, with one retained MID per changing group. Verify the parent chain and parameter response.

## Responses

| Event | Visible cause and settled result |
| --- | --- |
| Approach | Tier and chest relief at each opening, faint inlaid paths, permanent large circle or triangle marks. A separate rewind emblem identifies reset. |
| Turn | Click at the pivot, immediate new path and short eased frame movement. Allow another click during motion. Dark frames still show their detent. |
| Wrong | Widen a dim soft shaft towards the real contact, retaining a continuous core. Duck the dummy, puff dust once from the vase or stop on the plate. Throttle repeated flourishes while keeping contact visible. |
| Alignment | Contract to a narrow brighter core. Repeat the source shape on III. Place incoming sign beside the required shape. Show a broken cross or empty recess on mismatch, solid centre on match. Hue and audio are secondary. |
| Reset or pursuit | Rewind all poses and remove stale hits or block at the action with the shared threat cue. No new hint panel. |
| Solve | Give all rims a coordinated eased crest, latch a persistent luminous shape, link filled receivers to the niche and slide out the closed chest with a short chime. Leave the path readable until collection. |
| Return | Apply current poses, remaining guide and closed or opened chest without replay. |

Use game time, bounded animation windows, reusable components and no idle tick. Avoid new shadow lights, fog dependency, screen effects and per-frame topology work. Stop outstanding cues on replacement and world exit.

## Required skills

`girlsavior-procedural-objects`, `ue-procedural-generation` and `girlsavior-art-direction-and-readability` for recipes and visual hierarchy. `ue-material-graph-effects`, `ue-materials-rendering`, `rng-vfx` and `girlsavior-game-feel-and-juice` for the glass, rays and response. `gamedev-audio-designer` and `ue-audio-system` for short local cues.
