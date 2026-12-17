# Durable transitions and mission state

[Design](../../GameDesign/Mechanics/Expeditions/SuspendedExpeditions.md) · [Save rules](../../GameDesign/Mechanics/Progression/SaveProgress.md) · [Plan](ImplementationPlan.md)

## Step 55

Extend the campaign save subsystem and `GirlSaviorCampaignSaveGame` in `Source/GirlSavior/Save/`. Represent one foreground context, at most one active visit, an indexed set of suspended runs and acknowledged or pending receipts. A stable door maps mission, source region, location and mode to one eligible run. Re-evaluate the mode only on terminal close. Preserve a permitted VN resume alongside the Camp context. New Game replaces the whole campaign through the normal verified write.

Each entry references a bounded versioned record based on `GirlSaviorRuntimeExpeditionCheckpoint` and `GirlSaviorExpeditionCheckpoint`. Store the accepted plan, placement IDs and local transforms, source IDs, milestone and teaching facts, room visits, gates, actors, timers, side states, remaining cargo, chest choices and run-local upgrades. Keep an explicit early room ID, original incoming opening, original adjacent edge and safe standing marker. Freeze retreat charge on deposit. A committed re-entry checkpoint supersedes the older pre-activation checkpoint, even if the player quits during renewed defense. Carry weapon and support snapshots for crash restore within a visit. Campaign health, earned XP, permanent investments and equipment on a later visit come from the current campaign.

Validate bounded counts and byte sizes before allocation. Test 32, 33, 50 and rejection at 51 rooms, all currently reachable doors at their largest compatible sizes and synthetic growth beyond the current catalog. Measure total serialized size, staging memory and latency. If the combined state exceeds the verified bank budget, write immutable per-run payloads first, read back and validate, then publish their IDs, lengths and digests with the campaign bank. Keep referenced generations until neither bank needs them. Never evict a valid suspended run to fit a new one. Reject a duplicate run, stale generation, mismatched source, invalid edge, absent dependency or damaged payload before activation.

Use the campaign writer as the single publisher. A transaction carries campaign generation, run ID, monotonic visit number, event kind and stable reward source IDs. A visit can deposit once. A source can award once across all visits. Retry an uncertain write by checking both verified banks and its receipt first. If publication fails, retain the previous coherent state. Never combine a newer warehouse with an older run. A failed read offers recovery from a complete verified generation and preserves the unavailable entry.

## Step 58

1. Reuse the route exit and encounter settlement checks. Validate living hero, early room, mission state and threshold clearance. Resolve lethal damage first. Freeze simulation at the isolated boundary, capture every mutable run field and normalize coordinates. Preserve the previous safe state until the write succeeds.
2. In one publication move eligible stacks to stock, clear the matching bag entries, mark consumed sources, deliver a collected personal-request item once, preserve its consumed source and freeze interrupted rescue charge, save the suspended record, switch foreground to Camp and record the transfer summary. Preserve earned XP without replaying it. Only then open the inbound corridor. On failure allow verified retry or restoration of the previous active state.
3. Match the same door and exact saved run. Stage the early room at the corridor end using [socket alignment](World.md#step-57). Once the hero is fully inside, seal both sides, detach the temporary corridor and restore the original rear edge. Verify both directions, doors, enemies, cache and retreat. Commit a new visit, consuming the suspended index entry and writing the active gateway checkpoint together. Release the thresholds and timers. Failure leaves the previous suspended record and a safe route home.
4. Test Gathering 1/2, spend part of the transfer, switch slots, close the game and return. Confirm the empty first cache inside the gateway, traverse the prior room and return. Verify the same plan, current stats and frozen temporary modifiers. Repeat empty withdrawal. Confirm 2/2 on the original second source. Repeat with a claimed elite award, solved puzzle, unclaimed chest and spent hearth.

## Step 59

| Interruption | Committed result on restart |
| --- | --- |
| Outbound before entry commit, including a half-restored gateway | Camp with the original door and draft-independent saved equipment |
| After activation | Recorded active checkpoint, including a spur, pending upgrade choice or legal pre-portal state |
| Return before confirmed publication | Previous verified active record, preceding stock and no new transfer |
| Return after publication, including walking the tunnel | Camp at the correct approach with the committed door state and pending feedback |
| Report acknowledgement interrupted | Reopen only an unacknowledged result. Never repeat settlement. |

Use the results owner for final exit, completed early delivery and death. Consume the run and its temporary state, commit the remaining bag, mission receipt, eligible unlock and outcome, preserve unrelated runs and then admit Camp. Retain the separate rescue evacuation receipt through subsequent death. Abandon only from the suspended door after explicit confirmation. Keep already credited stock and XP. Release pending requests and do not pay a terminal success reward. Test the weapon-to-Gathering mode transition without changing the return destination mid-walk.

Main Menu Continue restores the foreground. An active checkpoint uses the shared world assembly and recorded arrival marker. Camp loads its door states. A saved story scene follows [the VN contract](../../GameDesign/Mechanics/VisualNovel/VisualNovelSaveAndExit.md). Do not use the player's current level to redraw a saved layout. Reproduce a forced process stop on each side of publication, failed write, failed report acknowledgement, New Game cancellation and retry.

## Required skills

Use `save-systems` and `ue-serialization-savegames` for atomic writes, `girlsavior-progression-balance` for rewards and health, and `girlsavior-expedition-world-assembly` for the restored gate and source checks.
