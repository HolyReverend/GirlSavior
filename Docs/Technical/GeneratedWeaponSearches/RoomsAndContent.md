# Step 30 · Room assembly and saved content

[Plan](ImplementationPlan.md) · [Launch and checkpoints](LaunchAndCheckpoint.md) · [Checks](Verification.md)

## Catalog and shell

Save `DA_ExpeditionAssembly_SupplyVault` and `DA_ExpeditionAssembly_AbandonedGuardroom` under `/Game/Data/DataAssets/Expeditions/`. Save `SupplyVaultGenerated` and `AbandonedGuardroomGenerated` under `/Game/Maps/TestMaps/` and add both to `MapsToCook` in `GirlSavior/Config/DefaultGame.ini`. The original maps remain the authored fallback and replay. Reuse 24 m end, straight and corner modules, the room connection standard and hosted entry protection. Provide deterministic candidate paths for the existing weapon profile's requested lengths. Two linear geometries per supported length demonstrate candidate variation. Use stable slot IDs based on the card and slot role. Keep the protected start and walkable retreat on the entrance side of the gate.

| Card | Introduction | Required room | Find | Final |
| --- | --- | --- | --- | --- |
| Supply Vault | One Pursuer, bypassable | Two Pursuers and one Shooter | `SupplyVault.ShotgunPickup` and the optional `SupplyVault.TrainingCache` with three Practice Stones | `SupplyVault.FinalCache` and final extraction |
| Abandoned Guardroom | One Shooter, bypassable | One Pursuer, one Shooter and one Charger | `AbandonedGuardroom.AssaultRiflePickup` | `AbandonedGuardroom.FinalCache` and final extraction |

Build `GirlSavior/Tests/AuthorGeneratedWeaponSearches30.py` with separate author, verify and activate modes per mission. Clone the fixed map for each shell, stage its persistent actors away from the assembly area, remove the original room actors and static route geometry from the shell, keep the encounter's class references, and bind the new catalog on the shell route. In the shell, use `GeneratedWeapon.Introduction` and `GeneratedWeapon.Required` for the two groups and retain each required enemy's authored checkpoint tag suffix. Runtime replaces its room prefix with the resolved room ID. Keep the weapon-specific pickup, chest assets and enemy definitions. Verify the saved references and actors in a fresh Editor process before changing the card policy. Keep the expected source IDs and role multiset in the readback check.

## Runtime assembly

- In `GirlSaviorExpeditionLayoutMaterializer.cpp`, keep shared module placement, manifest, door, entry camera and dynamic Recast checks. Add the linear weapon branch before rescue/Gathering fork and merge work. Keep waves disabled and use the existing placed enemies. Move the protected start and both exits into the resolved rooms. Move the pickup into `WeaponFind`, the chest into `FinalExit`, and both enemy groups into their respective rooms on the appropriate side of the gate. Keep the transforms deterministic, staged actor ownership with the shell, and state reset with the existing abort path.
- In `AGirlSaviorExpeditionRoute::BindRoute`, resolve the generated pickup's room by exact role, objective and source. Require its volume inside that room and select the final point and cache from `FinalExit`. Reuse the linear gate and confirmed death path. Before first-time pickup the final exit and chest remain locked. Retain the authored bindings for old maps and replays.
- Extend physical admission to validate the early approach, both sides of the clear gate, pickup and chest approach, floor and capsule clearance, and distinct interaction zones. Retain the encounter's normal nav, camera, enemy registration and readiness deadline.

## Required skills

- `girlsavior-expedition-world-assembly` for seams, linear materialization and cleanup.
- `girlsavior-expedition-content-validation`, `ue-data-assets-tables` and `unreal-engine-skills-for-codex:unreal-mcp` for saved authoring and readback.
- `ue-actor-component-architecture` and `ue-physics-collision` for placed payloads, actor lifetime and the gate.
