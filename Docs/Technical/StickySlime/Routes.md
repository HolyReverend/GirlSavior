# Generation and persistence

[Plan](ImplementationPlan.md) · [Quotas](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md#puzzle-and-trap-pacing) · [Shared trial rules](../../GameDesign/Mechanics/Expeditions/Traps/ExpeditionTraps.md#сундук-за-испытание)

## Catalog and fit

Use Tests/AuthorStickySlime.py via Unreal Python against the seven embedded mission catalogs under /Game/Data/DataAssets/Expeditions. Copy suitable floor variant settings into Runtime.StickySlime.I, II, III and I.Trial, II.Trial with role StickySlime. Preserve legacy rows and verify in a fresh process. No new map, placed actor or Blueprint defaults. In GirlSaviorMissionRouteGenerator draw one ticket per available family within trap quota and spacing. Exclude repeated families and reserve at most one trial when no guarded cache competes. Preserve combat fallback, tier ceiling, reserved straight links and mixed workload. Check slot payloads and runtime admission before materialization.

Under Expeditions/Rooms use TryResolveSlimeLayout for both validation and spawning. Require two directed active openings in a 24 m square. I and III are straight, II turns. Align +X to the chord between thresholds before applying the route transform. Straight rooms use the centre. On a turn use (outgoing direction − incoming direction) × 280 cm. This insets the doubled contour equally from both walls while preserving the segment heading. Check both turn signs against the dry bypass and arrival markers. Reject incompatible neighboring roles. I and II are quiet. III requires prior Pursuer knowledge and 3–4 ordinary Pursuers. Keep spawn, checkpoint, retreat and door space dry. Preserve slab, walls and existing floor instances. Seed by request and stable room ID.

## Lifecycle

GirlSaviorExpeditionLayoutMaterializer owns spawn, rollback and cleanup. Keep separate weak route references for floor and slime. Register each source in GirlSaviorExpeditionLaunchAssembly. Capture by room and family into the existing Trap side row. Validate variant, source, definition, cache and zero remaining time. Ready has no completion. Resolved records a finished trial and its independent claimed bit. Incomplete progress restarts on load. Restore geometry and visibility silently, including an opened lid. Queue SideChallengeUpdated on finish at a dry seam, then again on verified manual claim. Leave the hidden cache's query-only volume registered during admission. Gate use through the route and apply visibility on the actor.

Reuse the route's single trap reward slot, side cache ID and tiered material budget. Keep the cache hidden and unavailable until completion. Stage claim, lid and bag together using TryCommitFloorTrialReward and publish only verified state. Reject duplicate claims and contradictory rows. Rollback must leave the previous bank usable. Preserve pit claims even when both families coexist. No changes to historical IDs or save epoch.

## Required skills

Use `girlsavior-expedition-world-assembly` for openings, `girlsavior-expedition-content-validation` for catalog checks and `ue-serialization-savegames` for checkpoint validation.
