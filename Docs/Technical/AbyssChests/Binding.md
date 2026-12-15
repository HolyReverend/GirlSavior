# Reward binding and lifecycle

[Plan](ImplementationPlan.md) · [Fixed route IDs](../ResourceGathering/RouteAndPresentation.md) · [Reward transactions](../Architecture/CampaignAndExpeditions.md#loot-and-rescue-transactions)

## Authored data

Add `EGirlSaviorChestStyle` in `Expeditions/Loot/GirlSaviorChestStyle.h` with stable values Supply 0, Expedition 1, Final 2, Sealed 3, Puzzle 4 and TrapTrial 5. Add an editable cosmetic ChestStyle to UGirlSaviorLootCacheDefinition in GirlSaviorLootDefinitions.h. Set the following DA_LootCache_ suffixes with the authoring script. Reopen all eleven definitions under /Game/Data/DataAssets/Expeditions/Loot and Puzzles. Preserve all award fields.

| Definitions or known runtime context | Style |
| --- | --- |
| ResourceGatheringEarly, HuntStonebreakerSupply, Construction, RescueRiskBranch | Supply, including the optional construction pickup with no required guard clear |
| ResourceGatheringShared and ResourceGatheringFinal | Expedition, even with the extra unique roll at the exit |
| Final, HuntStonebreakerFinal and SupplyVaultTraining | Final |
| CapriciousDoor and MusicalPlates including ordinary side puzzle rewards | Puzzle |
| SpurMiniBoss physical reward reusing a puzzle definition | Sealed after victory. Keep the automatic elite ledger hidden. |
| Future physical trial reward | TrapTrial selectable and previewable now. Placement belongs with [trap mechanics](../Roadmap/FurtherMechanics.md). |

## Installation

Keep BP_ExpeditionLootCache, its saved overrides and the actors placed in /Game/Maps/TestMaps/ResourceGathering and generated shells. The first marked target is ResourceGathering.Cache.Early with DA_LootCache_ResourceGatheringEarly. The second is ResourceGathering.Cache.Shared. ResourceGathering.Cache.Final is optional. No migration of IDs, maps or save banks.

1. In GirlSaviorLootCache.h/.cpp give the actor an editable material default referencing the cooked instance. In game, wait for the reward binding because the materializer can assign IDs and definitions after spawning. In the editor preview a configured placed cache using a stable default seed. Leave clue actors without definitions alone.
2. In AGirlSaviorExpeditionRoute::RefreshLootPresentation project the active loot run ID, cache ID and resolved family before ApplyOpenedVisual. Obtain the run ID through a read-only accessor on the loot component. Use a stable hash of version, GUID and canonical ID text, independent of FName indices, global RNG, reward rolls and layout streams. A new run can vary. A repeated key reuses both parts. Never derive value from randomized contents.
3. Attach one transient non-colliding procedural component to the root and one to LidHinge, no navigation or physics cooking. Keep GC-safe references. Validate both parts and surface before suppressing just the native box arrays. On failure release generated parts and restore boxes. On replacement destroy old parts. Preserve actor visibility including unsolved puzzles. Actor teardown owns cleanup.
4. Keep interaction centered at (45,0,60), half extents (31,43,60) and its trace anchor. Hinge at (-32.5,0,42) rotates 0–105 degrees in 0.25 s. Preserve the existing interaction prompt, opening event, duplicate guard, checkpoint and reward paths.

| State | Visible answer and action |
| --- | --- |
| Hidden or blocked | Puzzle reward remains hidden until solved. A blocked visible chest stays shut with the existing condition and no award. |
| Available | Lid down and sign intact. Use normal interaction in reach. |
| Confirmed | Existing claim grants once and starts hinge motion. Shared target waits for the verified transaction. |
| Spent and restored | Raised lid and empty dark case. Repeat gives nothing. Silent restoration sets the saved endpoint without animation, a second grant or a fresh feed event. |

## Instance verification

Bind a material instance to both generated sections. A directly assigned base material fails installation and returns to the box fallback. With a matching recipe, check both slots and restore a changed override on its existing component. The [actor test](../../../GirlSavior/Source/GirlSavior/Tests/AbyssChestActorTests.cpp) deliberately replaces the lid finish alone and checks component identity and the restored instance. This catches a bad lid binding even when the case looks correct.

## Required skills

Use `ue-actor-component-architecture` for ownership, `ue-data-assets-tables` for style wiring, `girlsavior-procedural-objects` for moving parts and `ue-testing-debugging` for state tests.
