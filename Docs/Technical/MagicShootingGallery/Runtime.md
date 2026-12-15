# Gallery rules and integration

[Plan](ImplementationPlan.md) · [Tier and example diagrams](../../GameDesign/Mechanics/Expeditions/Puzzles/MagicShootingGallery.md) · [Rewards](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md#сундук-и-награда)

## Round clock

Add MagicShootingGallery under GirlSavior/Source/GirlSavior/Expeditions/Puzzles. One pure state holds tier, pair index, phase, hit bits and absolute game-time start. The curtain timeline below replaces the old countdown. Derive time remaining and every movement from game time. Sample again at contact so a delayed update cannot prolong an opening.

| Tier | Live round | Transition |
| --- | --- | --- |
| I | Three stationary discs for 12 seconds | All down solves. Timeout resets all on manual retry. |
| II | Two outer stationary discs and two inner carts on separate tracks for 18 seconds | Same retry as I. Preserve a clear line from the mark at both ends of each track. |
| III | Three 8-second pairs. Moving lane then shutter lane are left/right, middle/left, right/middle. Open on [2,4) and [5,7). Signal at 1.5 and 4.5. | Two distinct hits advance immediately to preparation. Timeout holds the failed pair, retaining completed pairs on manual retry. The third pair solves. |

AGirlSaviorShootingGallery owns FRound. Use FView for the clock, disc centres and all presentation events. Keep the previous pair in view until the cloth covers it. An approach sphere borrows BeginPuzzleDemonstration from the existing camera manager. End that focus on departure, threat, completion or teardown. While waiting for a retry, check the exact 150 cm boundary every frame, limit expensive threat queries to 10 Hz once the plume has faded and leave the static presentation alone. Check again on use.

Use local +X away from the player, +Y screen right, yaw 45 degrees. Place the mark at (-240,0,0) cm, aim centres near Z 96, row X 200, outer lanes within ±260. Keep the longest path under 600 cm. Use limited sinusoidal travel with smooth turnarounds. The interaction box sits inside the marked playing area. Support ordinary walking past both sides.

## Curtain timeline

Keep FRound as the sole clock. Countdown now means preparation, with a pending close, a draw and a short signal. Supply FView.CurtainOpen as normalized travel (0 closed, 1 open), SignalAge relative to the bell and FinaleAge relative to the end of closure. Negative ages are pending. Do not persist these values. Use the same game-time sample for poses and hit eligibility.

- Manual start and retry draw for 1.00 s. Ring the bell and seat the number drum at full opening, then allow 0.14 s of visual confirmation before Live. Give Live its full 12, 18 or 8 seconds. These timings except the specified draw and round lengths are initial tuning values.
- On III bank each of the first two pairs immediately. Keep its outgoing folded pose while closing over 0.34 s, hold fully covered for 0.06 s, reveal the next layout over 0.44 s and repeat the signal automatically. Only the new live interval admits shots. Hide changing props at full closure.
- Stop scoring on failure or solution. Close over 0.62 s and start the appropriate local finale. Preserve current score, misses and retry entitlement outside the fabric. Retry once at any point, consuming only unfinished closure before the one-second opening. Retire the haze immediately. Interruptions close from the sampled pose and clear pending transitions and pair credit without a finale. Use the same rule during the start signal.
- On a solved projection from disk set the settled closed pose and keep the cache ledger. An unfinished load starts closed at zero. Never replay transients. Tick only through visible motion, live play and the existing retry safety checks. Retire sounds and release local framing on teardown.

## Contact and lifetime

Spawn one AGirlSaviorShootingGallery through PlaceTableChallenges with a route-owned PuzzleAction and cache. Keep weak dependencies on encounter, route and chest. Resolve the matching FGirlSaviorSideChallenge by actor when needed because the array can move. Recheck pursuit on start and while active, including timeouts and at impact. Leaving the playing area or pursuit cancels the entire unsolved run including completed pairs. Restart manually from zero. Do not block a retry on an animation.

Add query shapes on the board responding only to HeroProjectile. Track each live disc or closed shutter, disable folded targets. In AGirlSaviorTestProjectile keep the launch game time for new combat shots only. At ResolveContact pass the actual hit component, shooter and launch identity for direct hero weapon shots. Reject held checkpoint shots, other instigators, pre-round shots, penetrating starts and duplicate hits. Preserve ordinary impact presentation. Resolve the final hit through TryResolve on the matching challenge. Leave it retryable if unlock fails. Stop updates at rest and remove cues on teardown.

## Generated routes

Add MagicShootingGallery as a side family in GirlSaviorRuntimeExpeditionTableGenerator. Use Runtime.MagicShootingGallery and Runtime.Transit.MagicShootingGallery with empty, II and III suffixes. Use a Python commandlet in GirlSavior/Tests to copy equivalent mirror templates under /Game/Data/DataAssets/Expeditions, update role and variant, validate all seven catalogs, save changed rows only and independently read back. Retain prior IDs, revisions and template digests. Draw by family within existing quotas, take the highest admitted tier, skip absent variants and preserve saved placements. No Blueprint changes or map imports.

Use the same budget-derived side award for the selected tier in live setup and GirlSaviorRuntimeExpeditionCheckpoint. Preserve the existing primary and historical mirror exception. Validate role, variant, tier, cache, source and awards before publication. Keep the puzzle record's mask, errors and hint zero. Only solved and the cache ledger persist. Project a clean idle stage on unfinished Continue, otherwise project the final score and correct lid silently. Unlock once, reveal a closed chest, allow one manual claim after motion. Add no new save trigger.

## Required skills

Use `ue-cpp-foundations` and `ue-actor-component-architecture` for lifetime, `ue-physics-collision` for sweeps, `ue-data-assets-tables` and `girlsavior-expedition-world-assembly` for admission, `ue-serialization-savegames` for replay.
