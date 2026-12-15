# Production example · reward chests

Start with the [six concept pairs](../../../../Docs/Technical/AbyssChests/Appearance.md#shape), [reward rules](../../../../Docs/GameDesign/Mechanics/Progression/UpgradeLoot.md#сундуки-и-награды-за-цели) and [role bindings](../../../../Docs/Technical/AbyssChests/Binding.md#authored-data). Inspect the [generator](../../../../GirlSavior/Source/GirlSavior/Expeditions/Loot/GirlSaviorChestGeometry.cpp) and [cache actor](../../../../GirlSavior/Source/GirlSavior/Expeditions/Loot/GirlSaviorLootCache.cpp) before changing a shared part. The original ChestLab experiment is useful for lighting and framing. The production actor defines how rewards behave.

## Preserve identity across a family

| Family | What must survive variation | Where to inspect |
| --- | --- | --- |
| Supply | Compact arch and one painted V | Follow the hoop highlight across the curved crown. Check the same shell with puzzle clues attached. |
| Expedition | Low roof and two painted Vs | Inspect both tubular grips at their mounts. Keep the deliberate corners of the flat roof. |
| Final | Tall pointed vault and faceted diamond | Check both nested arches on each end. The crown must stay pointed even with smooth shoulders. |
| Sealed | Crossing straps and round seal | Check the tapered rim in side light and where the straps separate during opening. |
| Puzzle | Stepped silhouette and square spiral | Preserve sharp turns and the matching latch symbol. |
| TrapTrial | Toothed bands and two stripes | Keep the teeth distinct. Report preview coverage separately from live placement. |

Resolve the actual definition, stable cache ID and any presentation override. In Gathering the optional final cache uses the Expedition style. Never infer the visual family from the word “final” or the rolled contents. Check other consumers such as the [Three Chests choices and separate reward](../../../../Docs/Technical/ThreeChests/Presentation.md).

## Build and inspect the assembly

- Keep one section on the case and one on the hinged lid. Use the [current footprint and hinge](../../../../Docs/Technical/AbyssChests/Binding.md#installation). Build lid vertices relative to the hinge. Keep fixed grips on the body, moving marks and clasp on the lid. Check that the hinge leaves still meet their barrels when open.
- Share vertices around a smooth tube. Align the normal with its radius and account for taper on bosses. Split the flat end caps and pointed ridge. Preserve distance along curved bands so the grain and engraving continue across segments. Test the actual feature, including both ends of a mirrored arch. Counting curved triangles alone can pass when the hoops survive but the arches are missing.
- Use the [surface channel definitions](../../../../Docs/Technical/AbyssChests/Appearance.md#surface). Keep grain aligned with the boards, use shorter rotated marks on metal and limit relief over paint. Retain the darker backing under the chevrons. Check under the Torch that the signs remain distinct in glare and the grain stays attached through the sweep.
- Reuse the installed parts when the recipe matches. Disturb only the lid slot, then rebind. Expect the intended `MI_AbyssChest` on both parts with component identities preserved. A base material as the **requested finish** must trigger the existing fallback. Check [actor recovery](../../../../GirlSavior/Source/GirlSavior/Tests/AbyssChestActorTests.cpp) separately from [geometry and sweep](../../../../GirlSavior/Source/GirlSavior/Tests/AbyssChestGeometryTests.cpp).

## Check the player's view

Compare the family lineup closed, halfway and spent. Show a second seed, then the same fittings under two lights. Frame the combined motion bounds. A detail crop can hide a detached foot. Inspect the base Torch approach to both marked caches, repeat the first claim, cold-load its open pose and check the second claim and optional reward independently. Expect no duplicate grant or replayed opening on Continue.

The [latest chest comparison](../../../../Docs/Technical/AbyssChests/SurfaceAudit.md) shows why triangles, vertices and allocated bytes need separate measurements. Smoother hardware raised the total triangle count while shared vertices reduced the installed buffer size. The open pose cost more in that sample even though the combined frame mean barely changed. Recheck each revision with the [comparison method](validation.md#compare-cost).
