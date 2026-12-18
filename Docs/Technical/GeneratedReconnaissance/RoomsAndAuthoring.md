# Step 32 · Reconnaissance rooms and saved content

> This page describes the earlier playable design and its checks. The current design removes regional unlocks and uses four shared Camp paths. [Current design](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md).

[Plan](ImplementationPlan.md) · [Authored payload and landmarks](../RegionsAndReconnaissance/RouteAndPresentation.md) · [Room connection standard](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomConnections.md)

Reuse the 24 m End, Straight and Turn modules. For each requested length supported by the existing Reconnaissance profile, author a direct and a turned course using aligned room openings. The linear path starts at the protected entry, passes an ordinary-wave approach, reaches the early refuge, then crosses the first landmark, an ordinary traverse, the second landmark and the final quiet exit. Additional rooms fit between the first and second landmarks. Keep the authored wave rules and use the existing Pursuer and Shooter profiles in compatible rooms. Both landmark rooms and the refuge are quiet. Preserve the base Torch and the recognizable tall first pillar and low second survey stand.

Create `/Game/Maps/TestMaps/ReconnaissanceBorderlandGenerated` and `/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_ReconnaissanceBorderland`. Add the shell to `MapsToCook`. Duplicate the authored world into the shell so the saved landmark actors, unique sources, lights and meshes retain their classes and local bindings. Strip the old room graph, static gates and encounter references from the shell. Preserve the encounter receiver, player start, protected ward, feedback presenter and placement payload. Configure dynamic navigation and a safe holding room while the generated map is admitted. Park payload outside the playable volume until placement.

In the materializer, resolve the five special positions from the admitted primary path. Place the early and final extraction actors and both landmark groups using known-safe interior positions, with valid approach and resume markers. Preserve each group's recognizable silhouette and yaw relative to its interactive point. Record original transforms and transient binding fields for cleanup. Bind the generated final gate to the survey's final connection ID. Check closed-gate collision, navigation landings on both sides, a walkable retreat without crossing it, and usable combat spawn approaches before releasing input.

Add `GirlSavior/Tests/AuthorGeneratedReconnaissance32.py` with repeatable author, verify and activate operations. The independent readback checks asset identities, mission objective and region, shell-local actor references, expected marker and source identities, all layouts, dynamic Recast and absence of old placed route geometry. Keep the authored map unchanged during shell authoring. Activate the saved definition's `Generated` policy with the new catalog after the authored assets validate.

## Required skills

- `girlsavior-expedition-world-assembly` and `girlsavior-expedition-content-validation` for room fitting, loading and cooked content.
- `level-design` for the established retreat and ordered objective route.
- `unreal-engine-skills-for-codex:unreal-mcp` for Editor Python and saved asset readback.
