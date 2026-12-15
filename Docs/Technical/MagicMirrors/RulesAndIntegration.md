# Magic Mirrors · rules and integration

[Plan](ImplementationPlan.md) · [Target behavior](../../GameDesign/Mechanics/Expeditions/Puzzles/MagicMirrors.md) · [Shared rewards](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md#сундук-и-награда)

## Optics

Under GirlSavior/Source/GirlSavior/Expeditions/Puzzles put the click counts, fixed layout and signed paths in MagicMirrors. Project only from tier and SwitchMask. Bit 0 and bit 1 retain the old A and B turns. Bit 2 extends A to its middle or last detent on II or records C on III. Reject unused bits and illegal combinations. Start at zero. Cycle the selected frame alone, even in darkness. Reset is the last action at a separate plinth and returns to zero. Do not randomize the solution.

| Tier | From zero | Completion |
| --- | --- | --- |
| I | A → dummy, then B. B → vase, then circle socket. | A and B turned, in either order. |
| II | A → dummy, absorber, B. B as on I. | A twice and B once, including B first. |
| III | Circle from left goes down to C, triangle from right goes up to B. A swaps these lanes. B starts at the top socket, turns to dummy. C starts at vase, turns to bottom socket. | Top receives circle and bottom triangle together. C alone lights two wrong sockets. A alone fills one. A then C and C then A solve. |

Emit contiguous segments with sign and focus, receiver arrivals and decoy hits. Focus the successful leg independently of later misses. A wrong sign in the wrong lane never earns a focused connection. Compare actual arrivals with socket shapes. Keep empty, mismatch and filled distinct. Use the same board orientation at all room rotations so each destination and index stays recognizable from the fixed camera.

## Launch and persistence

- Extend both Runtime.MagicMirrors and Runtime.Transit.MagicMirrors in the seven Table assembly catalogs under /Game/Data/DataAssets/Expeditions with II and III variants. Retain the current keys for I. Use an idempotent Python commandlet under GirlSavior/Tests to copy the corresponding templates, set tier and identity, validate and save only changed catalogs. Verify existing row digests on reload. Preserve family quotas. In GirlSaviorRuntimeExpeditionTableGenerator choose the highest supported tier within the slot budget before random module selection. Keep the eligible lower tier if a row is absent. Use the stored variant for replay.
- GirlSaviorExpeditionLayoutMaterializer binds the room, reward, action volumes and one presentation owner to FGirlSaviorSideChallenge. Build in room-centred centimetres and use the resolved seams for approach signs. Keep the centre region clear of thresholds. Destroy generated actors through the route owner on failure or teardown.
- In GirlSaviorExpeditionRoute keep contextual interaction verbs and the common combat lock. Suppress solution text and success banners. Recheck pursuit on use including reset. Preserve partial progress through combat and visits. In TryUse calculate the candidate first, unlock once via TryResolve and roll back on failure. Lock actions on success. A claim during motion must never pay early. Use the existing manual cache, one opening, permanent empty pose and existing departure and save triggers.
- Use the selected tier for side awards and approach marks. Freeze ordinary count from the mission budget plus tier and grant tier minus one special materials of the same group. Keep live initialization, checkpoint creation and Continue identical. Preserve the existing revision 4 serialized fields. In GirlSaviorRuntimeExpeditionCheckpoint and the Table reader validate family, variant, tier, pose and solved consistency before publication. Read into a candidate before projecting, preserve the saved reward, and apply final appearances without sounds or transients. Older I masks 0–3 remain legal. If a historical tier I room recorded just the two pivots, build its reset in the world and retain the original two entries for comparison and recapture. If an old tier I payout equals the full primary side reward, keep that frozen value through the next save. Reject any other discrepancy with the binding. Do not infer the tier of an existing row from current progress.

## Required skills

`girlsavior-puzzle-design` for solvability, `ue-cpp-foundations` for the model, `girlsavior-expedition-content-validation` for Table and cooked catalog parity, `ue-serialization-savegames` for replay and `ue-actor-component-architecture` for generated lifetimes.
