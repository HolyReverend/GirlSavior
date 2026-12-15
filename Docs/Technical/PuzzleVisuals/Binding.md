# Runtime ownership and restoration

Add pure geometry recipes under `Source/GirlSavior/Expeditions/Puzzles/Presentation`. Give each independently posed part an actor-owned procedural mesh with local coordinates. Upload validated data into section zero and use the shared opaque finish for solid props and a dedicated additive material for the optical path. Attach rigid pieces before registration, disable collision, overlap and navigation on cosmetic parts, and replace only named blockout pieces after successful creation. Reuse the geometry across state transitions. Rebuild when recipe inputs change. The existing interaction points continue to own their prompt and trace anchors.

| Owner | Setup and projection |
| --- | --- |
| `AGirlSaviorExpeditionPuzzle::BindPuzzle`, `AGirlSaviorPuzzleInteractionPoint`, `AGirlSaviorCombatDoor` | Bind the relief to the actual puzzle gate on fixed and generated routes. Reuse the generated gate when available. On a matching fixed opening, install the same Step 45 leaves from the room module defaults before attaching the two reliefs. Retain the original panel as fallback. Keep the 340 cm generated opening and retreat clear. Request/vase art uses the existing floor offset. Project intact/broken from the puzzle solved bit in `ProjectSolvedPresentation`. Live solve alone owns its sound. |
| `AGirlSaviorMusicalPlates`, `AGirlSaviorMusicalPlate`, `AGirlSaviorMusicalPlatesDisplay` | Keep player-foot sampling, signal timing, replay and pinned hint authority in the current puzzle. Attach the active surface and symbols to the existing state presentation, with a separate fixed base. Build the resonator for the actual phrase layout. The board remains readable after an error and on restoration. |
| `GirlSaviorExpeditionLayoutMaterializer`, `FGirlSaviorSideChallenge` | Use each stable room action index, independent of the frozen permutation. The three selection indicators have no reward definition. Project opened lids from the selection bit or solved correct choice. For mirrors, retain A/B and both current angles, the five segment visibility rules, source and receiver positions. Update the receiver from the same solved state. The independent reward stays hidden until unlock. |

Existing definitions, fixed maps and Blueprint subclasses inherit native presentation. Keep authored references and checkpoint versions. A fixed map supplies its authored identity and the admitted expedition supplies its persisted run ID. Preview worlds can use the authored identity alone. Generated layouts re-create actors from frozen inputs before the saved puzzle state is projected. Restore from state in both directions. Decorative actors must retire with the room or parent and must not register as additional interaction candidates. [Current puzzle contract](../ExpeditionPuzzles/PuzzleRuntime.md) · [Checkpoint contract](../RuntimeExpeditionGeneration/CheckpointAndContinue.md)

## Authoring and packaging

The [mesh writer](../../../GirlSavior/Source/GirlSavior/Expeditions/Puzzles/Presentation/GirlSaviorPuzzleMesh.cpp) uses local centimetres, +Z up and explicit outward directions for mirrored triangles. It combines the recipe salt `0x475001`, stable name, run ID, rounded anchor and part discriminator. The material receives a bounded integer through custom primitive data slot 0. UV0 gives the face projection in centimetres. Vertex RGB is linear albedo and alpha selects the finish class. Glass has a faint silver reflection. The source and solved receiver use the luminous finish. The beam reads a separate material described below.

Run [AuthorPuzzleSurface.py](../../../GirlSavior/Tests/AuthorPuzzleSurface.py) with the UE 5.9 Python commandlet, `GS_PUZZLE_SURFACE=Write` and `-AllowCommandletRendering -RenderOffscreen -d3d11` to update the shared material from [AbyssPuzzleSurface.ush](../../../GirlSavior/Tests/AbyssPuzzleSurface.ush). Clear the environment switch and run the same script in a new process to verify the saved graph. Keep `/Game/Art/Materials/Expeditions/Puzzles` in the cook list. The runtime lookup uses the saved material with its embedded shader code.

During assembly the camera writes the coverage of the original door surface. Hide the two separate opaque reliefs while that surface yields to the camera. Gate travel independently sets their visibility and local Y offset, so clearing the camera also works while both halves are parked. The selection chest reuses the Supply body with the separate clue attached at the hinge. Its identifiers stay outside the reward ledger.

## Mirror light

The parameters below describe the step 47 baseline. [Step 53](../MagicMirrors/Presentation.md) supersedes the five-path layout and its actor lights for generated mirrors. The [current board](../../../GirlSavior/Source/GirlSavior/Expeditions/Puzzles/GirlSaviorMirrorBoard.cpp) owns the signed paths, their materials and the receiver projection.


The five paths use explicit source and destination positions. Local +X always points away from the emitter, including the two reverse directions. A single open 16-sided frustum supplies normalized distance in UV0.X, the miss flag in vertex alpha and a radial normal. The material uses primitive slot 0 to select the world axis. [AuthorMirrorShaft.py](../../../GirlSavior/Tests/AuthorMirrorShaft.py) uses the same write and verify modes as the solid finish. [AbyssMirrorShaft.ush](../../../GirlSavior/Tests/AbyssMirrorShaft.ush) projects the view across the axis for a warm core and soft edge. A hit expands from 5 to 22 cm radius and keeps its output to the endpoint. A miss reaches 38 cm and fades smoothly over 8–98% of the recorded distance.

Each beam actor owns a transient shadowless point light. The linked path uses 105 lm at the midpoint and a 335 cm radius. A miss places 55 lm at 31% of the path with a 230 cm radius. Both disable specular, indirect and volumetric contributions. Side-challenge refresh applies the same visibility predicate to the segment and its light on input and restore. The room has two or three active lights. The character Torch and puzzle state own their original gameplay rules.

## Required skills

`girlsavior-procedural-objects` covers component ownership and fallback. `ue-procedural-generation` covers runtime uploads. Use `ue-serialization-savegames` when tracing existing Continue and checkpoint projection.
