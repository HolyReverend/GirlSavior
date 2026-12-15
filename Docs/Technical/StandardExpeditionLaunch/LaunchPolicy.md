# Mission launch policy and saved content

These bindings document the Step 28 rollout and retain the Liora policy reference. Live procedural cards are indexed with the [current catalogs](../Architecture/EntryPoints.md#table-catalogs). The planned replacement uses [physical entrances](../SeamlessExpeditions/ImplementationPlan.md).

## Step 28 card policies

| Mission | Route policy | Authored destination |
| --- | --- | --- |
| `Rescue.Liora` | Generated from the first departure using `DA_ExpeditionAssembly_RescueLioraEncounterRebalancePacing`. The serialized `AuthoredTeachingThenGenerated` value retains its teaching IDs for checkpoint verification. [Current contract](TeachingCheckpoint.md) | `RescueLiora` |
| `WeaponSearch.Shotgun` | Generated while the shotgun is locked. The authored map serves fallback and resource replay. | `SupplyVault` |
| `WeaponSearch.AssaultRifle` | Generated while the rifle is locked. The authored map serves fallback and resource replay. | `AbandonedGuardroom` |
| `Hunt.Stonebreaker` | Authored | `HuntStonebreaker` |
| `ResourceGathering.Weapon` | Generated with an authored fallback | Destination on `DA_Expedition_ResourceGathering` |
| `Reconnaissance.Borderland` | Authored | `ReconnaissanceBorderland` |
| `ResourceGathering.Borderland` | Generated with an authored fallback | Destination on `DA_Expedition_ResourceGatheringBorderland` |
| Development fixed test | Authored, with Step 27 temporary campaign ownership | `DeveloperExpeditions/FixedTestExpedition` |
| Development settlement trial | Authored, available through the existing optional test switch | Destination on `DA_Expedition_SettlementTrial` |

## 28A · Schema and authoring

1. In `Expeditions/GirlSaviorExpeditionDefinition.h/.cpp`, define `EGirlSaviorExpeditionLaunchPolicy` with `Authored`, `Generated`, and `AuthoredTeachingThenGenerated`. Add `FGirlSaviorExpeditionLaunchPolicySpec` as `LaunchPolicy` on the Data Asset and resolved `FGirlSaviorExpeditionSpec`. Its fields are `Policy` defaulting to `Authored`, typed soft `AssemblyCatalog`, and ordered `TeachingRoomIds`. Copy the definition into the spec in `MakeSpec`.
2. `FGirlSaviorExpeditionSpec::ValidateLaunchPolicy(FText&) const` checks policy values, the applicable rescue topology for Step 28 generation, a configured catalog, and unique, named lesson room IDs present in the authored rules. Authored mode permits clearing the policy while preserving references for rollback. Validate new departures and editor Data Assets at their boundaries. Keep policy validation out of the reusable mission check used by Continue.
3. Use `GirlSavior/Tests/AuthorStandardExpeditionLaunch28.py` to save `/Game/Data/DataAssets/Expeditions/DA_Expedition_RescueLiora` with the teaching policy and `/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraPuzzles`. Set `Rescue.Liora.IntroPursuer`, `Rescue.Liora.IntroShooter` and `Rescue.Liora.IntroCharger` in that order. Reread in a fresh Editor process. Reuse the saved room links, wave profiles, generated shell and both accepted catalog identities.
4. Extend `GirlSavior.Expeditions.Catalog.AuthoredMaps` to assert the policy on the saved card, its typed catalog, ordered room IDs matching the three one-enemy introductions, and the authored defaults on the remaining campaign cards. Preserve the existing map and generated saved-catalog checks. Before authoring, the saved policy assertion must fail on the original asset. After authoring, it must pass with the persisted fields.

Run the authoring script with the UE 5.9 Python commandlet and `GS_STEP28_POLICY_MODE=Save`. For readback, clear that environment variable and start a new process with the same script. Require the `GIRLSAVIOR_STEP28_POLICY_VERIFIED` marker and a successful exit for each pass.

<a id="runtime-admission"></a>

## 28C · Runtime admission

1. In `UGirlSaviorExpeditionSessionSubsystem::RequestLaunch`, resolve policy after mission access, trusted campaign, confirmed loadout, and support checks and before dispatch. With no override, route `Authored` and incomplete lessons directly to `DestinationMap`. Route `Generated` and completed lessons to the selected catalog with a fresh seed. Keep command-line generation variants, puzzle witnesses, and isolated seed, replay, and fault controls inside the existing Editor/Development branch. Preserve their historical catalogs and precedence.
2. In `Rooms/GirlSaviorExpeditionLaunchAssembly.h/.cpp`, keep the solver and fallback open to game targets. Supply the catalog explicitly as the first argument of `TryPrepareGeneratedExpeditionLaunch`, replacing the Boolean that selected a hardcoded path. Preserve the existing seed, replay, fault, and high-budget argument contracts. Restrict explicit-replay reading, test fault injection and forced budget changes at compile time. Keep fixed puzzle witness lookup and record export in their existing test scope.
3. Keep `ReadVerifiedAuthoredFallback`, catalog identity, matching rescue objective and awards, destination readiness, and existing claim and commit semantics. Use the same mission's fixed control for unmet geometry. On gate-required lengths use the verified blocking puzzle witness. Reject before dispatch if neither valid route can be admitted. Keep the existing Camp recovery after travel, with the input hold until a successful commit.
4. Distinguish intentional authored preparation, generated admission, and fallback in diagnostics. Preserve the typed catalog references on the launch until readiness. Use the visible serialized mission-to-catalog reference and both saved shell anchors in cook. Preserve the Step 27 Shipping exclusion.

## Required skills

- `ue-cpp-foundations`, `ue-data-assets-tables`, `ue-gameplay-framework` for reflected policy, asset resolution and travel.
- `girlsavior-expedition-world-assembly`, `girlsavior-expedition-content-validation` for route dependencies and saved bindings.
- `unreal-engine-skills-for-codex:unreal-mcp` for editor Python authoring and saved readback.
