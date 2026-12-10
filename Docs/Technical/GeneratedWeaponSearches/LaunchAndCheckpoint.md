# Step 30 · Launch and checkpoints

[Plan](ImplementationPlan.md) · [Room payload](RoomsAndContent.md) · [Checks](Verification.md)

## Mission identity and selection

- In `GirlSaviorGeneratedExpeditionLaunch.cpp` register `WeaponSearch.Shotgun` with `Shotgun`, `DA_ExpeditionAssembly_SupplyVault` and `SupplyVaultGenerated`. Register `WeaponSearch.AssaultRifle` with `AssaultRifle`, `DA_ExpeditionAssembly_AbandonedGuardroom` and `AbandonedGuardroomGenerated`. Require the exact mission, mode, reward, profile, region and catalog and destination identities. Use `RewardWeaponId` for the generated request objective. Include both shells in `IsGeneratedExpeditionShell` so inputs remain held until admission.
- In `UGirlSaviorExpeditionSessionSubsystem::RequestLaunch` freeze replay from confirmed weapon ownership as today. For a normal new search, admit the catalog from the saved launch policy. For an owned reward, keep the same card and original authored map. Keep the existing validation of access, loadout, campaign and claim before committing travel.
- In `ValidateAssemblyGraph`, accept a linear `WeaponSearch` shape with a unique early exit, one marked required encounter, an objective gate immediately from that encounter to the unique `WeaponFind`, and the final exit after the find. Require the exact reward ID on `WeaponFind` and the exact `RequiredWeaponEncounterIds` entry on the clear room. Keep rescue and Gathering graph semantics. Shape validation rejects alternate paths, pockets and puzzle reservations for this rollout.
- In `PrepareGeneratedSpec`, rebuild `Rooms` in `Shape.PrimaryPath` order. Map `RequiredEncounter` to `DefeatPlacedEnemies`, `FinalExit` to `RewardRoom`, and other roles to `PassThrough`. Reject wave or puzzle payload on a weapon plan. Keep existing weapon tuning, material sources, awards and selection profile. Load and hold referenced module classes until admission.
- Preflight fallback validates the same card's fixed map, reward, room links, placed enemies, points, chest and closed gate. Use the authored spec and original checkpoint path when it succeeds. If both routes are unavailable, keep Camp's preparation draft and return a diagnostic. In-world setup failures use the existing safe recovery and cleanup path.

## Portable layout and checkpoint

- Capture the stable pickup source in `WeaponFind`, the existing cache and both exits in their actual rooms, and the required encounter ID. The existing route checkpoint handles point transforms, closed/open gate state, weapon find identity, placed-enemy identities, carried bag and hero state. The portable layout stores catalog, seed, chosen modules, path links and entry markers.
- In `TryPrepareGeneratedCheckpointLaunch`, distinguish the generated request objective (`Shotgun` or `AssaultRifle`) from the route checkpoint objective (`FindWeapon`). Require `Weapon` run type for a Step 30 generated search and validate stable recorded sources against the rebuilt route before releasing input. Preserve the existing `ResourceReplay` checkpoint path for authored Gathering. Continue uses the saved destination and record even when the new launch policy is rolled back.
- Keep authored saves compatible. Preserve the original definitions, maps, points and source IDs. Future edits that invalidate resolved catalog payloads need a new catalog revision with the old packages retained while active saves reference them.

## Required skills

- `ue-gameplay-framework` for Table-to-travel and world admission.
- `ue-data-assets-tables` and `girlsavior-expedition-content-validation` for exact card, catalog and fallback identity.
- `ue-serialization-savegames` and `ue-testing-debugging` for checkpoint and settlement regression.
