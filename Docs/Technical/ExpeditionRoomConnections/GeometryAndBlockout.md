# 12A · Geometry and blockout

## Measure the participants

- [x] In a rendered combat fixture, record the scaled capsule diameter and full height of `/Game/Blueprints/Combat/BP_CombatCharacter`, `/Game/Blueprints/Combat/BP_EnemyPursuer` and every other enemy admitted to the first opening profile. Read the actual saved definitions and initialized movement/nav agent values. Record the Recast agent selected in this map, along with its radius, height, cell size and step height. Record which roles may pass. The Pursuer is the live test enemy. Stonebreaker stays arena-bound under its current rules.
- [x] Compute initial width from the greater of `1.2 × (hero diameter + Pursuer diameter)` and the largest admitted agent's width with measured clearance. Use the larger collision or navigation dimensions where they differ. Start height at `1.2 ×` the greatest admitted capsule or navigation height. Measure the smallest clear width and height after the open insert, frame and trim are in place.
- [x] Start with the candidates below. Measure the usable landing from the threshold to the first obstacle on each side. Walk, cross diagonally and step out of a live Pursuer's warning on foot with dash cooling down. Record the values checked in 12A with the pawn/enemy assets, camera, Torch preset and tested revision. Repeat with the final inserts in 12D.

| Parameter | Proposed first blockout, in cm | How to measure |
| --- | ---: | --- |
| Common grid step `S` | 200 | Snap room pivots and boundary midpoints. Each room dimension uses an even number of grid steps. |
| Clear opening width × height | 340 × 300 | Smallest unobstructed cross-section with the insert open, measured from finished floor. |
| Clear landing depth `D` | 400 on each side | Keep the entire opening width clear for `D`. Record side-step space outside the projected attack lane at the far end of the landing. |
| Insert reserve | 60 into each room, 30 beyond each jamb and 30 above the clear lintel | Measure the entire insert envelope including the closed collider and any visible sweep, with the open state free of obstructions. |

The dimensions above are test candidates. The `34 cm` radius and `88 cm` half-height in the native hero constructor and enemy defaults help size the first blockout. Blueprint scale, enemy Data Assets and the actual Recast agent supply the measurements used for approval. [Hero capsule](../../../GirlSavior/Source/GirlSavior/Characters/GirlSaviorCharacter.cpp) · [Enemy definition](../../../GirlSavior/Source/GirlSavior/Enemies/GirlSaviorEnemyDefinition.h)

## Place the saved fixture

The local origin is the center of the outer rectangle on finished floor. East is local `+X`, north is local `+Y`. Room rotation is yaw around `+Z`. The numbers below are multiples of `S` and all floors are on the same plane. First place `A1` and `B1`, then add `A2` as a second instance of room A in 12C.

| Instance ID | Template ID | Local width × depth | Center XY | Yaw | Active openings |
| --- | --- | --- | --- | ---: | --- |
| `Connections.A1` | `Connections.Straight` | `8S × 6S` | `(0, 0)` | 0° | `East` |
| `Connections.B1` | `Connections.Turn` | `6S × 4S` | `(7S, 0)` | 0° | `West`, `North` |
| `Connections.A2` | `Connections.Straight` | `8S × 6S` | `(7S, 6S)` | 270° | `East` (faces world south) |

| Pair ID | Opening ends | World threshold | Insert |
| --- | --- | --- | --- |
| `Connections.Arch` | `A1.East` ↔ `B1.West` | `(4S, 0)` | One open arch |
| `Connections.Gate` | `B1.North` ↔ `A2.East` | `(7S, 2S)` | One shared gate, starts closed |

The connected approach turns from `+X` to `+Y` in `B1`. Give room A prepared local openings `West` and `East`, with approved active sets `{East}`, `{West}`, `{West, East}`. Give room B prepared local openings `West` and `North`, with approved sets `{West}`, `{North}`, `{West, North}`. Both opened sides support entry or exit in the fixture. The unused `West` openings of `A1` and `A2` receive full wall caps. `A1` and `A2` touch along part of a side with no link. Keep that boundary solid on both sides. Initially certify the used rotations (A 0°/270°, B 0°), and test each declared rotation and opening set in the validator. Record additional turns only after verifying them on the modules.

- [x] Use flush floor sections with meeting edges, static walkable collision with no proud lip, and one visible surface per seam. Keep walls, decor and any frame halves inside their allocated volume. A single shared frame may occupy the agreed insert envelope. Give each exposed wall the same pawn, sight and projectile behavior as its adjoining geometry.
- [x] Give every opening that can receive an entry one local transform facing inward. Put the candidate marker halfway into `D`, then sweep the actual hero capsule on walkable floor. Move the marker if the capsule touches the gate/frame, another blocker or the outer contour. Keep markers and wave spawn slots distinct. A marker stores capsule-center height for placement with the measured hero, while the seam threshold remains on the finished floor.
- [x] Keep landing volumes clear of safe pockets, cover, traps and interactables. Put the spawn pocket in `A1` to the side of the open pursuit lane, away from the seam. Use enough low-cost graybox occluders and light control to reproduce the Abyss camera and Torch conditions. Check the route from the player's viewport.

## 12A execution record · 2026-12-02

The saved map is `/Game/Maps/TestMaps/ExpeditionRoomConnections`, built on source revision `ca965ac` with the Step 12 documentation in the working tree. Open it directly in the Editor. `Connections.A1` and `Connections.B1` have separate collision floors with their common edge at `X = 800 cm`, a straight lintel and four candidate entry markers. The prepared `A1.West` and `B1.North` openings are temporarily capped for this pass. The baked Editor navmesh returned a full three-point path in each direction across the straight join. [Authoring result](../../../GirlSavior/Saved/ExpeditionRoomConnections/12A/AuthorResult.json)

| Measured runtime participant | Scaled capsule diameter × full height | Movement navigation radius × height |
| --- | ---: | ---: |
| `BP_CombatCharacter` | 68 × 176 cm | 34 × 176 cm |
| `BP_EnemyPursuer` with `DA_EnemyPursuer` | 68 × 176 cm | 34 × 176 cm |

The actor measurements yield a 163.2 cm starting width and a 211.2 cm starting height before frame and playability allowance. The saved jambs and lintels give 340 × 300 cm of clear passage on both sides. The live Recast actor reports 35 cm radius, 144 cm height and Static generation. Its default resolution uses 19 cm cells and a 35 cm maximum step. The baseline uses the actual combat camera and an attached 950 cm Torch. This pass considers the hero and ordinary Pursuer. [Live measurements and saved collider bounds](../../../GirlSavior/Saved/ExpeditionRoomConnections/12A/QA/Run02/PIEResult.json)

The first PIE run that checked crossing found the Pursuer idle and both projected nav endpoints missing. On load, Recast replaced the inherited 99-tile instance with a 24-tile instance after the copied map's bounds were resized. A second bake in a ticking Editor after loading the saved bounds produced full two- and three-point paths, and they matched after saving and reopening the map. [First crossing run](../../../GirlSavior/Saved/ExpeditionRoomConnections/12A/QA/Run03/PIEResult.json) · [Rebuild and reopen](../../../GirlSavior/Saved/ExpeditionRoomConnections/12A/RebakeResult.json)

Rendered PIE then drove the hero straight from `A1` to `B1` and diagonally back through the same opening, with no change in capsule height at the seam. The live Pursuer also crossed both ways on complete paths from its native AI controller. Traces found level floor over 400 cm on each side and clear space between the jambs. Capsule sweeps and floor normals passed at all four candidate entry positions. The graybox jamb and lintel colliders are each 40 cm deep into their own room. The 60 cm reserve per side and the lateral and overhead reserves remain candidates for the later shared gate. [Grounded crossing, paths and entry checks](../../../GirlSavior/Saved/ExpeditionRoomConnections/12A/QA/Run04/PIEResult.json)

A rendered warning from the `B1` side exposed an opaque foreground jamb. The jambs and lintels at the join now use the existing `CameraFade` material and camera overlap response. The wall collision stays active. The reopened map also verifies explicit blocking for pawns, both projectile channels and combat occlusion on all perimeter pieces and temporary caps. `BlockAll` previously inherited Ignore on the three project combat channels. [Before foreground fade](../../../GirlSavior/Saved/ExpeditionRoomConnections/12A/QA/Run05/B1LockedPursuerWarning.png) · [After foreground fade](../../../GirlSavior/Saved/ExpeditionRoomConnections/12A/QA/Run06/B1LockedPursuerWarning.png) · [Collision check after reopen](../../../GirlSavior/Saved/ExpeditionRoomConnections/12A/QA/Run06/OpeningOcclusionResult.json)

The final 1280 × 720 PIE run reopened the revised map in a fresh process. Both hero and Pursuer crossings, the flat landing samples and all four capsule entry checks passed. In both rooms the hero walked out of a locked fan. Both attacks finished without damage while dash still had 0.23 s in `A1` and 0.19 s in `B1` before it was ready. The `B1` swing check started 320 cm inside its 400 cm landing. Closer to the lintel a warning can be visible through the camera fade while the combat occlusion ray still cancels the swing. Keep the two checks separate when adding the shared gate. [Final PIE result](../../../GirlSavior/Saved/ExpeditionRoomConnections/12A/QA/Run07/PIEResult.json) · [Final PIE log](../../../GirlSavior/Saved/ExpeditionRoomConnections/12A/PIE7.log)

## Required skills

Use `level-design` for openings, landing space and the playtest. Use `girlsavior-expedition-world-assembly` for fitting the modules, `ue-physics-collision` and `ue-ai-navigation` for the measured capsules, blockers and traversable clearance, and `girlsavior-visual-review` for the viewport check.
