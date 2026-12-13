# Step 33 · Catalog authoring

> Historical step record. [Current Table generator](../../../../../Docs/GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md)

Compose complete shapes offline from compatible opening, middle and objective sections. Save resolved slot centers, roles and explicit links in the existing assembly catalog, so the planner continues to fit modules and the live materializer continues to validate the actual map. Preserve stable semantic slot and source IDs, existing shape records, revisions and assets needed to reopen recorded runs. Verify saved assets through native selection and cold Editor readback before enabling new candidates.

## Liora pilot

Use the ordinary `DA_ExpeditionAssembly_RescueLioraPuzzles` catalog. Base the authoring on the roles, variants and gate bindings in `AuthorExpeditionAssembly14B.py` and `AuthorGeneratedPuzzles15D.py`. Add a compatible corner variant beside the existing straight Pursuer introduction. Keep its threat, wave, clear approach, cover and exits. Keep slots 1–5 as the protected start, Pursuer, Shooter, Charger and early exit. Retain the fork, two equal branches, risk cache, shared approach, Liora altar and independent rescue gate. On length 12 the blocking Capricious Door guards the shared passage before the quiet approach.

Compose the five exact [11-room courses](../ExpeditionRouteAssembly.md#пять-опорных-раскладок-для-11-комнат). For 12 rooms combine early sections and distinct branch/tail sections around a compatible blocking junction. Verify the puzzle's local exit and request point, separate rescue gate, retreat from both lanes and no bypass, cap or overlap at a physical seam. Keep one optional side pocket only where the existing policy and modules admit it.

## Catalog rollout

Extend each existing generated catalog with compatible section families at each of its supported lengths. Reuse the accepted shell, authored fallback, module classes, roles and source IDs. Extend admissible turn variants only where the saved module and mission payload fit them. Keep one stable end-room module and comparable local landmarks and interactions within each card. Verify that navigation bounds cover all accepted layouts. Use the existing authoring scripts for saved asset paths and conventions. [Table matrix](TableIntegration.md#card-and-mode-matrix)

Derive the required navigation volume from the union of complete room footprints in current and retained layouts, with a seam margin. Recheck the cold-saved volume against the same union. A diagram or a center-point check can miss the far side of the final gate. Admit the route that reaches the furthest edge in a cooked build.

Both weapon locations preserve their placed introduction and required clear. Give the middle a compatible, useful encounter or optional choice where it currently leaves a long empty stretch. Keep the early exit and a quiet recovery area. A turn in a quiet corridor and an encounter with a different approach are measured separately in play. [Weapon-route player follow-up](../../../../../Docs/Technical/Roadmap/PlayableBaseline.md#weapon-route-playtest-follow-up)

## Geometry checks

For each fixed campaign budget, card and supported length, collect admitted layouts and reconstruct complete paths from placed centers and linked openings. Align the start and first passage, allowing a quarter-turn. Report ordered outward entrance and exit directions per ordinal room. Report shifts in room centers separately. Require at least N − 3 variable intermediate positions for each complete path family, including both branches separately. Verify a pair that differs by room 3 and a pair with a shared opening and later passage variation. Check the five illustrated Liora courses individually even if additional compatible courses are available.

## Required skills

- `girlsavior-expedition-world-assembly` for section fitting, modules, gates and live retreat.
- `girlsavior-expedition-content-validation` for saved payload, geometry samples and cooked dependencies.
- `ue-procedural-generation` for deterministic section composition and reproducible samples.
