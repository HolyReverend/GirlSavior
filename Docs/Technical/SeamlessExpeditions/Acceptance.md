# Rollout and evidence

[Integrated plan](ImplementationPlan.md) · [Checks for suspended runs](Persistence.md) · [Inventory](ResetAndTests.md)

## Step 60

Route every playable mission through the shared entrance and access policy. Resolve doors from the current catalog. Use the same rule for map information, a locked door and entry. Bind visible prompts and the correct return anchor in each saved Camp variant. Preserve the Development-only test controls outside the player route.

| Ordinary path | Required observation |
| --- | --- |
| Fresh and taught Liora | Both generate. Three introductions receive credit only after spawn and a verified checkpoint. Retreat from a partially completed rescue, re-enter and evacuate once. |
| Both regional Gathering doors | Locked region, 1/2 deposit, repeat visit, 2/2, optional chest and quest item. Show only the correct door state. |
| Shotgun and rifle searches, then both owned-location replays | Preserve introduction and required clear, item delivery and loss. Switch the existing entrance to Gathering with the right reward and no duplicate pickup. |
| Hunt | Distinguish side guardian and marked target, one chest and one mission receipt. |
| Reconnaissance | Verify Table II requirement, ordered landmarks, map loss or delivery, unlocked region and completed door. |

Suspend Gathering and Hunt, advance a third outing, purchase an upgrade, change support and reopen the first two in reverse order after a cold restart. Include different local transforms, spent campfire, changed health, pending story, frozen side reward and one broken entry. Verify isolation and cancellation. Remove the old launch and resume controls, input shortcuts, direct map dispatch and stale prompts. Trace all callers before retiring dependencies. Re-run the discovery ledger and exercise menu startup, New Game, death and fixed Development maps separately.

## Step 61

Drive gate presentation from confirmed states. Test wall fade, camera bounds, warm and cold lighting, actual opening, occluded actors, muted audio and reduced effects. Show the sign, eligibility, saved progress, delay, retry and deposit using shape and text. Verify 1280 × 720, 1920 × 1080 and ultrawide. Compare approach from both sides with starter Torch, walk, maximum speed, dash, reversal at each threshold and repeated door changes.

Measure baseline versus new build on the same target PC and settings. Record cold and warm runs by mission, including 50-room rescue. Track planning, disk IO, game-thread spawning, navigation, checkpoint readback, time inside the sealed room, time waiting at each gate, frame-time percentiles and worst frame, peak RAM/VRAM, actor and handle counts. Report the proportion ready before arrival over at least 100 crossings per reference hardware profile. Evaluate the design target of 95/100 and the project's 60 FPS goal separately. Repeat with throttled IO, rapid cancellation and stalled loading. Optimize prefetch, frame slices and residency before changing the walk length. If full residency fails, retain complete logical plans and validate incremental activation with pursuit, retreat and dormant timers before enabling it.

## Step 62

1. Build Editor Development, run the focused groups and complete discovered suite. Record pass, warning, fail, skipped and undiscovered counts. Match the [retirement ledger](ResetAndTests.md#step-54). Reopen saved levels and verify cooked dependencies without the archive.
2. Walk normal rendered PIE and packaged Win64 Development paths from Camp. Repeat on a clean profile and after verified restarts. Include all nine launch modes, both exits, 50-room detour restore, equipment changes, failed setup, pending dialogue, interrupted writes and recovery. Confirm world and pawn identity across live crossings. Include a repeated 100-cycle soak alternating entry, reverse, suspend, re-entry and final settlement. Compare settled memory, transforms, timers, listeners and namespaced object counts with the warmed baseline.
3. Retain reproducible input, seed, campaign epoch, route digest, visit and door IDs, transition trace, build hash, screenshots, timings and test receipts. Use [Win64 verification rules](../ImplementationRules.md) and isolated profiles. Obtain separate player feedback on direction, delay, return recognition, camera, legibility, reward fairness and desire to replay. Update the baseline only after acceptance. Apply [cleanup after acceptance](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance).
4. Repeat Magic Shooting Gallery through a physical entrance, interrupt, return and confirm its single reward. Preserve the existing acceptance of [step 63](../Roadmap/PlayableBaseline.md#step-63). Carry the same entry and re-entry cases into all later mechanics.

## Required skills

Use `ue-run-tests` and `ue5-performance-packaging` for packaged evidence, `girlsavior-expedition-content-validation` for plan sampling, `girlsavior-art-direction-and-readability` and `girlsavior-visual-review` for the gate, `gamedev-audio-designer` for the mix and `girlsavior-expedition-pacing` for the human route check.
