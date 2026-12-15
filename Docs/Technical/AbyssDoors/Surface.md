# Procedural surface and travel

Author `/Game/Art/Materials/Expeditions/M_AbyssDoor` and editable `MI_AbyssDoor` through `Tests/AuthorAbyssDoor.py` with embedded `AbyssDoor.ush`. Use the [vertex contract](Recipe.md#envelope-and-vertex-contract). Expose tint, contrast, weathering and pattern controls. Vary broad dirt near the foot, pits, chipped edges, polished scratches, grain and roughness by stable face coordinates and seed. Cut a repeating angular engraving into straps using a second seed choice. Filter small marks at distance. Use a single masked lit material with separate roughness and metallic outputs. Keep hero and attack cues dominant.

Custom primitive data 0 drives the [foreground cut](../AbyssWalls/Surface.md#closed-panel). Keep a low rail and use ShadowReplace to preserve shadow coverage. Slot 1 drives opening distance. Move vertices sideways in local Y, transformed into world space. Keep the visible panel rigid up to the jamb. Limit travel there by clamping each vertex to a point just inside the 30 cm reserve. The resulting hidden edge must stay behind stone, including rings. Keep the stationary frame. Suppress parked leaf pixels in both shadow and colour if necessary. Check both ends and intermediate travel at every yaw. No geometry rebuild per frame.

The installed recipe uses 174 cm of travel. At each vertex the permitted shift is the smaller of the requested travel and 200 cm minus the absolute lateral position. Every moving triangle spans less than 30 cm laterally. The first clamped vertex therefore belongs to a triangle already behind the jamb. At rest in the open pose both render passes discard all moving faces. The bronze foot tops out at 21 cm, below the minimum camera cut. Slot 2 chooses diamonds, chevrons or paired angular cuts independently of the geometry stream.

Use the UE 5.9 Python commandlet with rendering enabled to create, connect, compile and save. Update loaded expressions in place on reruns. In a fresh process compare embedded source, graph outputs, parent, primitive data indices and native module references. Inspect cooked shader logs and rendered views for fallback.

## Relief and contrast

The [surface revision](../AbyssWalls/SurfaceAudit.md) separates the dark iron straps from the wood and bronze under the base Torch. The incised pattern uses its projected screen width for edge filtering. Feed grain, pits, chips and engraving into the [shared relief graph](../../../GirlSavior/Tests/AbyssSurfaceRelief.py) using the existing face coordinates. `SurfaceRelief` controls the resulting normal on the instance. Check that the marks move with the wood, the brass silhouette remains clear and the opening retains a continuous sill.

## Required skills

Use `ue-master-material-authoring` for controls, `ue-material-graph-effects` for motion, masking and shadow coverage, and `girlsavior-visual-review` for rendered comparisons.
