# Admission and walking space

[Selection](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md#как-сборка-выбирает-головоломку) · [Plan](ImplementationPlan.md)

## Room coordinates

Use Rescue.Room.MediumStraight at yaw 0 for the Hunt pilot. The entry is west, the outbound seam east at X 900 cm. Room-local Z zero is the floor. Keep the central 340 cm corridor and both door landings free. Put the lock on the approach jamb and use the action volume just inside it. Use a single shared layout for navigation, motion, footprint placement and automation.

| Feature | Local XY in cm | Purpose |
| --- | --- | --- |
| Lock interaction | 740, 255 | Side of the gate, clear of the parked grille |
| Plinth | 525, 335 | Low stone base under the feet |
| Pier | 290, 475 | Short solid obstacle, 140 cm square |
| Long way | 540, 675 then 95, 675 | Jump off, cross behind the pier |
| First exit | 95, 300 | Approach along Y 240 on foot |
| Free flight | Variable | Round the bends through both sides and the far half of the hall after a missed cut. |
| Second corner | −390, 650 | Rest indefinitely at timeout, approach diagonally from the main lane |
| Reward | 450, −430 | Existing off-lane niche |

Allow tuning after capsule tests. Keep the 34 cm hero radius, key silhouette and collision separate. Check every leg and both shortcuts, including the near side of the pier, and fail a malformed fit. Use the room transform for all points. The lock and capture point use +90 cm action anchors.

## Wiring

Read and append to `/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_HuntStonebreakerEncounterRebalance` using an idempotent Editor Python authoring pass under GirlSavior/Tests. Derive a distinct RunawayKey I row from Hunt.Stonebreaker.Variant.CapriciousDoorI. Restrict its module, orientation, family, source, cache and definition. Preserve prior rows and revision. Save the definition under the sibling Puzzles folder. Reopen it and validate all references. Create DA_LootCache_RunawayKey with the shared puzzle style and a distinct display name. Reuse the reward policy and generated shell. Keep existing authored Blueprint point properties for old rooms.

In GirlSaviorRuntimeExpeditionTableGenerator reserve an eligible shared slot before the quiet approach after EarlyExit, within the physical budget. Draw equally between compatible key and vase families. The first rollout uses 30–40 physical rooms. Below 30 the base puzzle quota is one. Four spurs above 40 need more terminal families for the complementary puzzle and battle draws than the two separate side challenges provide. The ordinary route covers these sizes. On the current Hunt card levels 8 and 9 give 34 and 39 rooms. A blocked recipe uses Three Chests or Magic Mirrors at a terminal, with distinct families and regular side/battle quotas. Count the blocker in pacing, density and mandatory load. Keep the three-link spacing, two ordinary fights per challenge, goal and hearth checks. Retry the ordinary unblocked recipe when no eligible fit remains. Never reroll recorded assignments on Continue.

In GirlSaviorRuntimeExpeditionAdmission validate one shared outbound gate and a real terminal puzzle. In GirlSaviorExpeditionLayoutMaterializer verify plan, role, incoming approach, action points and gate. Spawn owned actors through PlacePuzzle, keeping route cleanup on partial failure. Check both directions to the early exit and the reward and no entry-to-objective path while closed. Keep the final objective gate independent.

## Required skills

`girlsavior-expedition-world-assembly` for seams and rollback, `girlsavior-expedition-content-validation` and `ue-data-assets-tables` for the saved catalog, `ue-physics-collision` for clearance, `unreal-engine-skills-for-codex:unreal-mcp` for editor authoring.
