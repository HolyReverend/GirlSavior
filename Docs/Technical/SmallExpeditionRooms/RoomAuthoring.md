# Small module assets and Liora layouts

Author `BP_RescueRoomSmallStraight` and `BP_RescueRoomSmallTurn` in `/Game/Blueprints/Expeditions/Rooms/`. Reuse the production room meshes/materials and module conventions. Each template has a 6 × 6 footprint on the existing 200 cm grid. Author the floor, walls, jambs and lintels at the new dimensions with the module transform at scale one. Straight openings face opposite directions and corner openings face adjacent directions. Retain a 340 × 300 cm clear portal, level floor and 400 cm seam landings. Set the entry markers inside both thresholds with capsule clearance. Save class defaults, then derive matching catalog templates from those defaults. Use the existing visual language for the forward and retreat openings. [Seam standard](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomConnections.md) · [Production authoring example](../../../GirlSavior/Tests/AuthorExpeditionAssembly14B.py)

An idempotent Editor Python authoring script builds additive assets and reads them in a fresh Editor process. Derive core and expanded entries from the accepted Liora shapes. For East Arc, place both comparison inserts after the last teaching fight and before the altar. In the full short comparison, use five common inserts and one symmetrical insert per branch. Place the designated checkpoint between quiet approach and altar. Retain the old physical and content signatures for readback, including the verified optional puzzle pockets and the long blockers. Use straight inserts in the Liora routes. Check the turn in a transient 24 → 12 corner → 12 straight → 24 chain. With one centered corner between large rooms, the large centers would differ by only 1,800 cm on each axis and their footprints would overlap by 600 cm on both axes. Check world-space footprint disjointness and the 1,800 cm spacing at a centered small-to-large seam. Save the shell nav bounds from the union of old and new footprints plus the existing margin. Check the holding area and floor clearance. [Step 33 nav authoring](../../../GirlSavior/Tests/AuthorLioraRouteVariety33.py)

Save and reopen the new Catalog, the two modules, the Liora expedition definition, and the generated shell. Validate metadata against the saved Blueprint defaults and check transformed bounds after spawn. Verify the cooked inventory contains both catalog generations, all small modules, the shell, all authored fallback packages and their existing puzzle/phase bindings.

## Required skills

- `girlsavior-expedition-world-assembly` for scale, openings and traversal.
- `girlsavior-expedition-content-validation` for verified saved and cooked references.
- `unreal-engine-skills-for-codex:unreal-mcp` for Editor or Editor Python authoring.
- `level-design` for floor plan and sightline checks.
