# Chase and persistent state

[Mechanic](../../GameDesign/Mechanics/Expeditions/Puzzles/RunawayKey.md#механика) · [Layout](Assembly.md) · [Checkpoint contract](../RuntimeExpeditionGeneration/CheckpointAndContinue.md)

Use AGirlSaviorExpeditionPuzzle as the sole gate owner with a family-specific chase helper. Keep designer tuning and sounds in the puzzle definition. Bind a stationary lock and mobile catch point to the existing route point registry. Use the ordinary AGirlSaviorExpeditionRoute interaction selection, reach, sight and live hero checks. Suppress the old sign, vase and guides for this family.

| State | Transition and observable result |
| --- | --- |
| Perched | On a safe approach turn, hop and run the long side. At the lock repeat the clue without consuming progress. |
| Running | Use a fresh seeded course per attempt, with rounded corners, sampled arc length and a 15-second game-time limit. Accelerate over 0.65 seconds to the hero’s expedition running speed. Slow down over the last three seconds. Check the first exit across frame boundaries. Stop there if the player cuts across or blocks it. A dash ending near the running key also stops it. A dash passing through does not count. |
| Waiting | After a miss, sweep the remaining room-wide path for walking cuts. At 15 seconds settle at the second corner. Blend into the resting pose over 0.65 seconds, accepting interaction immediately. Remain seated with a persistent marker and «Поймать ключ» in reach. No timeout or automatic pickup. |
| Held | A valid catch hides the moving point and changes the lock to «Вставить ключ». Preserve on retreat and during combat. |
| Inserted | Recheck threat, gate and cache, unlock once, then open collision immediately. Leave the key in the lock, expose the separate closed chest and allow forward travel before claim. |

Use HasThreatAtPuzzle on a bounded cadence and synchronously before a change. Show the common blocked reason. Reset uncaught progress on threat, departure or invalid position. Ignore damage and support. Disable chase work after solve and release owned presentation on teardown. No delayed action may outlive the room.

Persist the captured bit only for RunawayKey in revision 4's existing SwitchMask byte. Preserve it in solved records. Reject invalid masks, lost capture, mismatched source order, gate and loot before applying. Persist no movement clock or cosmetic state. A pre-catch snapshot returns to the plinth. Apply state silently, including an already claimed cache and bag. Use the existing safe checkpoint queue for durable progress and verify the actual committed snapshot.

## Required skills

`girlsavior-puzzle-design` for the two actions, `ue-cpp-foundations` and `ue-actor-component-architecture` for lifetime, `ue-serialization-savegames` for compatibility and `ue-testing-debugging` for state tests.
