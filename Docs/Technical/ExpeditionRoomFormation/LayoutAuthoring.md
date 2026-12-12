# Fitting and room roles

## Inputs and outputs

Use the accepted saved catalogs for the two Gathering regions, Supply Vault, Abandoned Guardroom, Hunt and Reconnaissance as input. Use the Step 35 Hunt catalog for its accepted optional blocker and 18 m policy. Use the existing `DA_ExpeditionRoomConnectionStandard1m` and `BP_RescueRoomMetric*` classes in `/Game/Blueprints/Expeditions/Rooms/`. Copy template data from class defaults, set the destination region on each catalog template row and verify physical opening frames, permitted yaws and active opening sets. Create a versioned `DA_ExpeditionAssembly_<card>RoomFormation` for each shell under `/Game/Data/DataAssets/Expeditions/`.

Retain the base slots, variant eligibility, waves, loot, stage and payload IDs. Copy the core shape into the new catalog with new departures disabled. A core row is the proof of the expanded route's mission contract. Apply a valid 18 m footprint and its compatible template choices to the core and expanded rows together. Keep the 24 m source catalogs available for their recorded runs. Give each new departure shape and inserted room and extra seam deterministic IDs derived from the core shape or seam.

## Fit a course

1. Read the core graph, ordered paths, openings, protected start and all gates. Choose 12 m insertions only on ungated arch seams. Keep a reserved puzzle seam and mission gates attached to their original endpoints. Preserve both endpoint payloads, the start's east-facing threshold and the previously allowed ingress of each special room.
2. Compute the path and total independently using `(3 * count + 1) // 2`. For a linear course, put the entire path delta on distinct route seams. For a loop, subtract the base branch-only rooms and eligible pocket from the difference between target total and target path. Insert that many rooms on **each** arm and the rest on shared seams. For a linear optional pocket, spend any extra pocket count on its leaf seam. The current six cards need no new pocket role.
3. Use a straight connector on a selected seam when keeping the original direction. Its half-span adds 12 m to the center-to-center distance. Fit directed thresholds in 1 m cells with adjacent center spacing equal to the sum of half-spans. Both loop arms must close on the same merge with their respective arrival directions. Refit the whole candidate together, checking every room pair for overlap. A 12 m turn between two 24 m halls can overlap those halls and needs a fit check. Preserve distinct early turns across supported lengths. Prefer alternate insertion sets that preserve the base shape's route directions when the initial fit fails.
4. Choose one explicit small checkpoint on a shared ungated approach, clear of the reward and gate, using the marker for the actual incoming side. Prefer a seam on the approach to the required objective after the early exit. Hunt's quiet approach and both independent gates must retain their roles. All other small entries record visits. Keep existing mission event checkpoints.
5. Treat exact room counts, full bounds, gate reachability, volume coverage and intended active openings as hard checks. Compare geometry from the first aligned opening. Sample every admitted base length, both loop arms and neighboring new runs. Preserve the differences expected from Step 33 wherever the same eligible route families exist. If a candidate cannot fit, try another complete fit at that same length. At runtime the current bounded admission and verified authored fallback handle failed assembly.

Gathering base lengths 9–12 require respectively 14, 15, 17 and 18 physical rooms per path, and 15, 17, 20 and 21 total. Use 0, 1, 1 and 1 inserts on each arm and 5, 4, 5 and 5 on the common path. For rectangular loops, test inserts on the same axis in both arms. Medium fork and merge work as a pair when a single resize shifts closure. In the nine-room case every eligible common arch is subdivided. A straight east-facing start can delay visible divergence to room four. Test a compatible turn with the full collision fit and preserve the start frame. Record the observed first difference and any boundary forms where approved protected geometry constrains it.

## Size eligibility

| Role | Placement |
| --- | --- |
| Added connector and its selected checkpoint | 12 m straight or turn. Two openings, empty authored quiet variant, incoming pursuit allowed. |
| Explicit Quiet Fork and Merge | 18 m for a valid three-opening fit. Verify no local waves, signs from both travel directions, and a clear retreat. Retain a large quiet fit for an incompatible geometry. |
| Interactable, cache, landmark or existing blocking puzzle | 18 m when authored payloads, repeat permissions, anchors, action and retreat lanes fit within the envelope. Respect the accepted Hunt EastRun blocker. Objective anchors needing the large envelope stay 24 m. |
| Start, refuge and extraction, arena, lessons, required battles and active waves | Keep the accepted role and clearance in 24 m. Preserve the protected approach and existing enemy group. |

The Unreal authoring entry point is `GirlSavior/Tests/AuthorExpeditionRoomFormation36.py`. Use a read-only verification mode and separate saving of catalogs from shell activation. Load exactly one route and nav volume per shell. Fit navigation bounds to the union of old and new room envelopes with the existing margin, retaining the holding-floor and staged-source separation. Reopen assets in a new editor process after saving. Keep the prior author's files and baseline assets usable for their accepted witnesses.

## Required skills

Use `level-design` for approach and movement, `girlsavior-expedition-world-assembly` for seams, `girlsavior-expedition-content-validation` for graph sampling and saved assets, `ue-data-assets-tables` and `ue-editor-tools` for authoring, and `ue-ai-navigation` for shell bounds.
