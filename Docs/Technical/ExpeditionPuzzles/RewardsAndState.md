# Step 15 · Puzzle reward and run state

## Resolved launch data

Propose `FGirlSaviorResolvedPuzzle` in `Expeditions/Puzzles/GirlSaviorExpeditionPuzzleTypes.h`. The launch and layout record carry zero or one value. Record the room instance, stable puzzle instance ID, family and layout IDs, definition asset, role, actual tier, input and prop anchor IDs, ordered sequence or request ID, optional gate connection ID, chest anchor and cache ID, material group and normalized `FGirlSaviorMaterialAward` batch. The fixed and generated paths use the same value contract. Reject duplicate IDs, an invalid role/tier pair, actor and asset mismatches, missing material rows, unsupported group/tag combinations and invalid quantities before unlocking control. [Layout and launch binding](SelectionAndAuthoring.md)

- [ ] Add `GirlSaviorPuzzleRewards.h/.cpp` under `Expeditions/Puzzles/`. Implement `TryResolvePuzzleReward` with inputs for the existing resolved launch budget, selected role and tier, validated mission reward group, and seeded reward stream. Return the group and normalized awards, validated against the mission material table. The budget should come from `ResolveExpeditionLaunchBudget` once per launch, including the authored fixture path. Use the stored `D` directly at the two inclusive lower thresholds. [Existing budget API](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorExpeditionSelection.h) · [Reward amounts and examples](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md#стартовый-расчёт)
- [ ] Reuse the mission material table from the loot profile. Author its explicit puzzle material group with an ordinary and special ID where the playable tier uses them. Rescue selects Support (`EchoThread`, `ResonancePrism`). Weapon uses `TwilightAlloyShard` and `HardenedCore`. Explicitly eligible Training cases use `PracticeStone` and `EmberCrystal`. A card allowing Weapon and Support, or leaving a group open, draws one of those groups with equal chance using a stable reward-only stream. Match each row’s group and tier. Store the exact resulting IDs and counts. Starting with the same record and changed campaign progress cannot alter the reward. [Material data](../../../GirlSavior/Source/GirlSavior/Expeditions/Loot/GirlSaviorLootDefinitions.h) · [Material catalog](../../GameDesign/Mechanics/Progression/UpgradeMaterialCatalog.md)
- [ ] Add `Tests/ExpeditionPuzzleRewardTests.cpp` under `GirlSavior.Expeditions.Puzzles.Rewards`. For below, exactly on and just above `1.50` and `2.00`, assert the corresponding design column for gate I and side I/II/III. Also assert the full-precision Hunt example at `1.7625`, side I payout selected under room limit III, support/weapon/eligible-training pairs and stable mixed-group draws. Reject invalid or non-finite budgets, unknown rows, mixed groups within one reward and unique rewards.

## Chest and bag

`AGirlSaviorExpeditionRoute::PopulateLootSources` constructs `FGirlSaviorRunLootInit`. `UGirlSaviorExpeditionLootComponent` uses those definitions to initialize run caches. `TryOpenCache` applies the whole batch to the bag before setting `bOpened` and publishing the existing loot commit. `AGirlSaviorLootCache` owns the lid visual. Use that transaction and existing feed, inventory and settlement. [Route sources](../../../GirlSavior/Source/GirlSavior/Expeditions/GirlSaviorExpeditionRoute.cpp) · [Loot transaction](../../../GirlSavior/Source/GirlSavior/Expeditions/Loot/GirlSaviorExpeditionLootComponent.cpp) · [Existing cache tests](../../../GirlSavior/Source/GirlSavior/Tests/ExpeditionLootCacheTests.cpp)

1. Extend `FGirlSaviorRunLootInit` in `GirlSaviorExpeditionLootTypes.h` with the admitted puzzle cache ID and resolved awards. Reuse `BP_ExpeditionLootCache` and a puzzle display definition for the name and presentation. Accept the new exact batch by cache ID as its validated fixed runtime award. Validate against the same material table and restore rules as existing sources. Existing authored definitions keep their fixed and random-pool behavior.
2. Add a puzzle condition to the route’s availability check and the loot component’s direct cache claim check. Use the bound puzzle’s committed solve as the authority for unlocking that claim. Bind the puzzle before loot initialization and commit the solve to the bound loot owner before revealing the interaction. The closed chest is hidden and unreachable while unsolved. On solve reveal it with the gate state, retaining a zero bag delta.
3. Use the optional chest action at normal reach. On award failure keep the lid closed and allow retry. On success use `TryOpenCache` and the existing publication sequence. Keep the open visual on revisit. Test pre-solve direct claim, award overflow with no partial mutation, repeated or late interaction, loss/exit rules and a fresh run. The ordinary optional cache and final objective cache keep their own IDs and conditions.

## Step 17 state handoff

Expose a typed `FGirlSaviorPuzzleRunState` with the admitted puzzle ID, solved flag and Musical Plates error/hint unlock state. Keep the live attempt sequence cursor and show timers transient. Derive the puzzle door, broken vase or complete set of symbols, and chest presence from the stable puzzle state. Read the cache’s `bOpened` and awards from the existing `FGirlSaviorRunLootSnapshot`. On a future restore the puzzle state, door, cache and bag come from the same boundary. Check that the door state agrees with solve, a claimed cache requires solve, rewards match launch data, and the bag and cache snapshot validate together.

| State | Steady projection |
| --- | --- |
| Unsolved | Gate closed for the blocking role. Initial usable prop state and hidden chest. An unfinished Plates attempt restarts at `AwaitShow` with the recorded hint/error state. |
| Solved, unclaimed | Gate open for the blocking role. Solved prop and visible closed chest with its resolved award. |
| Solved, claimed | Gate open for the blocking role. Solved prop and visible open chest. The awarded materials are already in the same bag snapshot. |

- [ ] Check the three steady projections and a rejected inconsistent state in memory. Apply state before control, with no solve effect, lid animation or fresh feed credit on projection. A genuine solve from restored unsolved state can emit its normal effects. Step 17 owns the durable capture/restore, autosave schedule and reopen-through-Camp scenarios. [Checkpoint rules](../SaveSystem/GameplayIntegration.md#expedition-checkpoint-capture-in-step-17) · [Full puzzle continuation checks](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md)

## Required skills

- `ue-cpp-foundations` and `ue-data-assets-tables` for the typed launch/loot payload and authored material configuration.
- `ue-run-tests` for reward boundaries, state consistency and cache/bag regressions. `ue-serialization-savegames` for defining the later checkpoint handoff.

## 15B record

The fixed Development fixture prepares Gate I's reward from the launch budget and the trusted Support material profile. The normal cache owner rejects direct collection before puzzle unlock. After unlock, `TryOpenCache` applies the stored award batch and publishes one positive loot commit. The actor reads the same unlock state on initial binding or in-memory replacement and projects door, props and cache visibility without playing the solve effect. Tests cover exact thresholds, blocked and repeated claims, failed capacity checks, inconsistent snapshots and clear solved/unsolved projections. The durable checkpoint and selector record belong to later passes. [Automation](../../../GirlSavior/Saved/ExpeditionPuzzles/15B/Integrated02/index.json)

## 15C record

The fixed Side I fixture starts at `D = 2.00` and resolves four `EchoThread`. Side III uses a temporary hero level of seven for launch selection, which gives `D = 2.14` and resolves six `EchoThread` plus two `ResonancePrism` on a fresh isolated campaign. Either solve uses the award batch already admitted by the loot owner. Revealing the hint changes the sequence display. The cache stays closed until a separate claim, and the entrance sign loses the chest icon after collection.

The reset at an authoritative loot replacement is independent of whether the unlock flag changed. An unsolved replacement clears the transient show and partial input, while the stable solved projection restores the row and chest without playing the solve cue. The live actor retains its hint through ordinary room exit and threat interruption. Step 17 owns durable hint and error persistence.
