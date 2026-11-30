# Combat feedback audit

Use this for a weak-feeling move, a cue lost in a busy frame, or a request to assess feedback already in the game.

## Trace the event before proposing a layer

For each relevant moment, record the real event and its source, what the player must perceive, current cues and where they are authored, competing cues, and the proposed change. Trace the outcome through C++, Blueprint, and the assets that actually play. An event or asset name is a lead. For visual review, use the camera and active light of a reproducible scenario. Mark what was inspected, tested in play, or remains a hypothesis.

| Moment | What to compare |
| --- | --- |
| Attempt versus actual action | What the player perceives on the press, cooldown rejection, accepted shot or dash, and recovery |
| Contact and outcome | Where contact occurred and whether the response matches a surface, block, barrier, HP loss, protected dodge or kill |
| Threat | When the warning appears, the actual time and region of danger, and what ends or cancels the cue |
| Busy combination | Which warning, ally aura, muzzle flash, projectile, hit or HUD message wins attention, and whether the next safe move is still visible |

## Specify the response

For the changed effect, give the triggering phase or outcome, anchor, onset and end, meaningful cue and optional layer, priority, unit of repetition, concurrency limit when needed, and fallback. Say what happens on rapid repeat, cancellation, death, expiry, and room exit when relevant. Use existing authored settings and tuning points. Effects follow gameplay state. Their options and instance limits preserve input timing, movement, damage, collision, cooldowns, protection and accurate warnings.

Prioritize a timing or readability fix over a layer that adds little information. Give one small change worth trying first and state how to compare it with the baseline. If the cue fails in a busy fight, test high event rates and shape or value contrast before increasing brightness. Require a measure of frame cost or active instances only when the change or event rate makes cost material.

## Worked overlap

For a shotgun volley while a charger locks its lane and an automatic support effect fires, compare the existing volley against stronger local recoil and a tighter impact sound. Keep actual pellet contacts and the charger boundary legible. Use a different shape and shorter persistence for the friendly effect. A dust burst may yield to the lane warning. The player should be able to point to the lane boundary and start a valid escape during the actual warning. Repeat with the base Torch at the edge of its light, sound off, and several volleys close together. Compare response timing and ask which action changed the outcome. Check normal and reduced effects against the same damage, protection and threat lifetimes.
