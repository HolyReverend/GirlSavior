# Three Chests runtime

[Plan](ImplementationPlan.md) · [Existing code](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorSideChallenge.cpp) · [Selection](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md#как-сборка-выбирает-головоломку)

## Binding

Keep the runtime Table generator and saved catalog untouched. In GirlSaviorExpeditionLayoutMaterializer.cpp, PlaceTableChallenges spawns BP_ExpeditionLootCache for the one registered Room.Reward and three non-loot indicators. Retain the shared definition for frozen awards and checkpoint compatibility. Present the supplies label and Supply style specifically for this reward. No saved BP instance changes. Reopen through a fresh generated route.

Keep Action0 mimic, Action1 seal and Action2 junk. Preserve the six lexicographic permutations of role-to-seat indices drawn with FRandomStream(layout seed XOR 0x1ADE3FC2). Mount raised seats in a shallow arc around the room centre, facing the camera at yaw −135°, sides turned inward. Separate centres by about 300 cm or more. Place the trace point 173 cm in front of its lock and 90 cm above the floor, with half-extents 67 × 62 × 96 cm. Use the existing tier I preview 265 cm outside the actual entrance threshold. Clear its chest mark on claim, including after reload. Keep the inspection plate in front and niche beyond the arc on one side, within the compact footprint. Keep exit landings clear. Use no decorative mesh collision.

## Projection

AGirlSaviorExpeditionRoute selects one reachable action via FindNearestAvailablePoint. Use neutral prompts and the plaque inscription, a concrete response to each error and a distinct instruction to open the revealed cache. Recheck HasThreatAtPuzzle on interaction and explain a blocked action. Only accepted interaction calls FGirlSaviorSideChallenge::TryUse. Invalid index, retired target, threat, failed unlock or duplicate must leave progress and effects alone.

Use bits 0 and 2 for mistakes. Require errors equal population count, hint after both. Seal unlocks via TryResolve and TryUnlockPuzzleCache, retires all three points and leaves the bag unchanged. While hidden during the first 0.58 seconds, the cache cannot be selected. A claim during visible travel parks the cache before normal lid animation. TryOpenCache alone credits the frozen award once. Keep PendingSideCheckpointRoom on accepted changes. Preserve GetTableSideAwards, campaign write coordination, checkpoint format and mirror and battle paths.

Refresh projects current state into UGirlSaviorThreeChestsPresentation owned by the room's temporary scenery. Keep weak links to the choice and reward actors. Compare against the previous mask and solve state for live events. On Read followed by Refresh, cancel transient motion and project closed, exposed or solved poses immediately. The ledger restores the reward lid. Do not replay any reaction on restore. Only untouched state arms a future first-approach peek. The sign and its reward light read the claimed state from the rebound ledger. No incremental loot grant or additional write on restore. Ordinary return preserves the same actors. Release temporary components with the materialized actors.

## Required skills

Use `ue-cpp-foundations` for weak references, `ue-actor-component-architecture` for lifecycle, `ue-physics-collision` for reach and `girlsavior-puzzle-design` for the action contract.
