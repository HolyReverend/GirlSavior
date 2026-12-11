# Step 31 · Rooms and encounters

## Saved assets

Create `/Game/Maps/TestMaps/HuntStonebreakerGenerated` from the saved `HuntStonebreaker` map and add it to `DefaultGame.ini` MapsToCook alongside the original. Keep the route, encounter, presenter, lighting, dynamic Recast bounds, protected start and its support geometry, authored extraction points and caches, marked target, and authored arena column, floor markings and footprint. Retain the arena's floor and opening axes through the standard 24 m straight-through module, with the original relative positions for the authored payload. Use a single reserved arena variant and a fixed arena orientation with an open approach along +Y and the gated forward seam along +Y. Remove duplicate room geometry, old encounter registers and the original door from the shell. Stage actor payloads outside the playable space until placement. Tag groups for the ward, early and final extraction lights, and arena geometry. Retain the actor-reference link from Route to the single authored marked target.

Create `/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_HuntStonebreaker`. Reuse the common room standards and saved 24 m module Blueprints. For each admitted length use a straight and a turned approach, sharing the initial egress axis and the oriented goal suffix. Layout order is protected Start, ordinary combat and retreat, varied middle rooms, quiet approach, HuntTarget, then FinalExit. Give ordinary room variants compatible saved profiles and open arches. Keep Start, refuge, quiet approach, target and final chambers free of ordinary reinforcement profiles. Read back the catalog, mission, authored arena actor groups and wave settings from disk. Keep the authoring script repeatable and give activation its own explicit mode.

## Live placement and binding

Extend `FGirlSaviorExpeditionLayoutMaterializer` using the existing manifest, room spawn, navigation, readiness and cleanup flow. Move the protected-start group and the extraction payloads to their resolved rooms. Move the marked actor and its cover and markings together using room coordinates. Bind the target's fixture bounds to the generated combat volume extents, preserve spawn facing, and assign the stable checkpoint marker to a walkable arena approach. Assign cache room IDs and leave their objective requirements and awards intact. Keep the target gate distinct from ordinary wave progression. Check paths from the entry and the arena approach to the early exit and from the far side of the gate to the final payloads. Validate target capsule fit and column placement before arming play.

Permit waves on generated Hunt in `AGirlSaviorExpeditionRoute::BindRoute` on the same scoped basis as generated Gathering. Keep identity validation on the placed target, distinct role registration, budget and wave navigation. Use the existing credited elimination, gate opening, upgrade and settlement sequence. Normal waves consume ordinary roles. Use a separate actor of the same elite role in the credit regression to prove it cannot satisfy the objective.

## Required skills

- `girlsavior-expedition-world-assembly` for joining, placement, retreat and cleanup.
- `girlsavior-expedition-content-validation` for shell, catalog and cooked reference readback.
