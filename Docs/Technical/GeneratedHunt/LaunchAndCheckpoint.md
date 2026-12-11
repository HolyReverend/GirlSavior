# Step 31 · Launch and checkpoints

## Fresh launch

Keep the original destination and room rows on `DA_Expedition_HuntStonebreaker`. Set the existing launch policy to Generated and link `DA_ExpeditionAssembly_HuntStonebreaker` only after saved asset readback. The Camp controller and `UGirlSaviorExpeditionSessionSubsystem::RequestLaunch` retain the committed Liora prerequisite and the same mission ID. The shared generated preflight consumes the saved type snapshot, progression and seed. Register only the Stonebreaker mission, target ID, Hunt profile, catalog and known shell in `GirlSaviorGeneratedExpeditionLaunch.cpp`. Retain the checked original map as the fallback when a fresh layout cannot be resolved. Verify its saved mission, retreat, target, gate, caches and exits before permitting fallback. An invalid original route yields a launch error and leaves the campaign in Camp.

The live catalog supplies two linear shapes for each length exposed by the shipped Hunt tuning. Admission for this card requires one pinned mission-target variant with the exact `Hunt.Stonebreaker.Target` objective in the penultimate slot, one gate directly from the arena to FinalExit, and EarlyExit before the arena. Use the existing graph and wave planner to enforce length, selection costs and connectivity. `PrepareGeneratedSpec` constructs room steps in primary path order. Only the target room uses `DefeatMarkedElite`. The final and all remaining rooms use `PassThrough`. Compose the enemy roster from the marked role and the resolved wave profiles. Check the target against the already trusted `Hunt` spec and reject rescue payloads and mismatched layouts.

## Continue and fallback

Use the existing generated layout record and checkpoint schema. Snapshot the Hunt run type and one marked-elite objective using the stable target ID. Capture the marked target as a portable layout source in the HuntTarget slot along with the two exits and the two caches. Capture room, profile, seam and gate IDs through the existing common path. Let the combat checkpoint retain the target's actual enemy identity, alive or dead state and health. Restore with the recorded destination, shape, placements and profiles. Require the exact target and sources before live admission, and let the existing route and loot restore checks enforce the agreement among target death, awards and gate. A missing or changed layout fails to Continue through the existing recovery path. Legacy authored checkpoints and fresh verified fallbacks use the original map and stay on the authored checkpoint path.

## Required skills

- `girlsavior-expedition-world-assembly` for graph admission and exact layout replay.
- `girlsavior-expedition-content-validation` for the mission, profile and destination links and fallback package identity.
