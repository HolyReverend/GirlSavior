# Campaign storage and transaction lessons

[Implementation lessons](../ImplementationLessons.md)

## Moving work out of active play

The first rescue save in a loaded v4 campaign decoded the companion bank again and compacted 2,334 old reports on the game thread. With identical bank bytes and the same injected byte store, the active save went from 285.07 ms to 9.61 ms. Opening the campaign in Camp still took about 333 ms.

- Trace the first mutation against an old, large save as well as a fresh profile. Measure campaign opening, the first live write and later writes separately. Split raw I/O from decoding, hashing and validation when a total obscures the cause.
- Prepare expensive legacy conversion in private at a safe boundary. Keep the existing read view and bank generation authoritative until a verified commit publishes the candidate.
- Use identical input bytes for before-and-after timing and count the expensive operations. Label which measurements use an injected store and which use real files.

## Planning for history growth and disk cost

In v5, compact retry records still accumulated inside the 16 MiB campaign bank. The first v6 design moved them outside the bank and created 682 files while migrating a near-limit fixture. The real Win64 transfer took about 2.98 seconds. Larger bounded migration pages reduced that to 22 files and about 112 ms. Normal writes still use smaller batches. Cold loading must verify the referenced history as it grows.

- For a growing collection, identify what the game must still remember after the visible report expires. In campaign history, an old run needs its ID, request kind and canonical input digest to distinguish an exact retry from conflicting input. Keep complete receipts when a game rule still relies on them.
- Estimate maximum record count, bytes and storage operations separately. Exercise a data set near the current limit and then grow it beyond that limit. Measure migration, a normal write and cold reopen through the actual backend when physical I/O cost matters.
- Record where the remaining cost lands. A one-time migration, a synchronous Camp load and an active gameplay write have different timing requirements.

## Preserving the commit boundary during failures

Review caught two retry hazards. Page staging could fail before the code marked the attempt, letting an exact retry skip fresh bank checks. A newer bank could also regain valid history after recovery of the older bank, even though its own bytes stayed the same.

- Write down what becomes visible at each step. For a bank with separate history pages, verify the referenced copies before publishing the inactive bank. Keep the previous good bank and its required history readable until the candidate is verified.
- Once staging can touch storage, recheck both banks under the same lease before retrying. Re-evaluate a previously damaged or unavailable candidate if its validity depends on files that can reappear. Matching bank bytes prove only that those bytes are the same.
- Inject faults at the page write, page read-back, bank write and bank read-back boundaries. Verify the visible generation, rewards and exact replay after restart. Cover recovery after a page returns and keep history during reset whenever a bank survives.
- When a new run reward enters terminal settlement, test the same intent while pending, in a full receipt and after compaction. Preserve the byte encoding of legacy archive inputs. Check that the reward accepted by the live ledger also satisfies the receipt at numeric limits so an otherwise valid end of run can still settle. [Step 16A transaction](../HeroWeaponProgression/CampaignTransactions.md#16a--xp-and-the-terminal-receipt)
- When a checkpoint records newly granted loot, compare it with the previous verified bag plus the new award. A total that merely covers the award can hide a missing grant when the player already has that material. Before settlement applies losses, require the submitted original bag to cover the checkpoint. Verify both boundaries with a nonempty stack of the awarded material. [Step 17 transaction](../ExpeditionCheckpoints/CampaignTransactions.md#commit-and-retry)
- When a checkpoint starts storing a source's resolved awards, match the source's ordering contract. Gathering caches keep their authored rows and append the random draw. A lexical-order check rejected the first checkpoint on the saved map while the one-row fixtures passed. Capture the saved multi-row asset, validate positive unique entries, and compare the saved draw with the original definition on restore. Keep the separately posted objective award canonical. [Step 18 checkpoint](../ResourceGathering/Persistence.md#restore-and-validation)
- When restoring room progress, rebuild the gate's remaining defender bindings from stable source IDs. Resetting the count alone can leave a restored enemy absent from the defeat callback. Validate a checkpoint marker against its admitted run, destination, receiving room and trigger before changing the route. Exercise a later checkpoint and an earlier checkpoint on the same bound route. [Step 17 route contract](../ExpeditionCheckpoints/RouteAndObjectives.md#route-identity-and-entry-markers)
- When staging a transition before the live world adopts it, validate dependent scheduler records against the destination phase. Rescue evacuation replaces the charging wave profile, so a reservation from that profile cannot travel in the same generation. Preserve the wave schedule and verify that an unaffected reservation still restores. [Combat checkpoint state](../ExpeditionCheckpoints/CombatAndRunState.md#restore-by-dependency)
- A pause acquired inside an actor update does not stop that update from finishing. Return immediately after an initial checkpoint failure acquires pause, before activation or wave scheduling. Retry the frozen request after an unchanged or uncertain reply. A definitive rejection uses Camp recovery, because repeating the same rejected request cannot publish a checkpoint. [Live checkpoint coordination](../ExpeditionCheckpoints/Acceptance.md#17d-live-checkpoint-and-continue)
- A stable campaign generation can survive Camp travel without changing, so it cannot identify the world issuing Continue. Compare the caller with the game instance's current world and reject a world in teardown before arming another travel request. [Trusted resume](../ExpeditionCheckpoints/ResumeAndAcceptance.md#travel-and-readiness-handshake)
