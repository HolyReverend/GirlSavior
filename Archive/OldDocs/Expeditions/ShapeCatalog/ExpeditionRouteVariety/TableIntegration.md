# Step 33 · Table integration

> Historical step record. [Current Table generator](../../../../../Docs/GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md)

## Card and mode matrix

The existing non-rescue destination suffix in the table identifies `DA_ExpeditionAssembly_<suffix>` and the `<suffix>Generated` shell under `/Game/Maps/TestMaps/`. The original map, named by the same suffix, is the verified authored fallback.

| Card | Catalog or destination suffix | Launch and objective contract |
| --- | --- | --- |
| `Rescue.Liora` | `RescueLioraPuzzles` catalog, `RescueLioraGenerated` | `RescueLiora` remains the intentional lesson until its ordered introductions are committed. Afterward generate until Liora is rescued. Preserve both branches, puzzle gate, altar, early exit and evacuation-gated final access. Preserve the existing verified rescue fallback. |
| `ResourceGathering.Weapon` | `ResourceGathering` | Preserve both objective caches, branch and retreat. Preserve the optional copper ring once opted in, its source and delivery transaction. |
| `ResourceGathering.Borderland` | `ResourceGatheringBorderland` | Keep region access, the two ordered caches, early exit and final access condition. |
| `WeaponSearch.Shotgun` | `SupplyVault` | Generate before and after ownership. Keep placed introduction and required clear, early exit, training and final caches, weapon pickup only before unlock and its normal extraction settlement. |
| `WeaponSearch.AssaultRifle` | `AbandonedGuardroom` | Generate before and after ownership. Keep the card's distinct introduction and clear, early exit, final cache and weapon delivery only before unlock. |
| `Hunt.Stonebreaker` | `HuntStonebreaker` | Preserve access after Liora, the marked elite, valid retreat before its defeat, reward gate and settlement. |
| `Reconnaissance.Borderland` | `ReconnaissanceBorderland` | Preserve Table II and target-region access, the two ordered landmarks, retreat and carried survey, final gate and region unlock on successful delivery. |

## Weapon-location Gathering

Use the same weapon-location catalog and generated shell after unlock. Keep the card identity, mission access and the existing `bReplayForResources` branch in the trusted launch and route. The generated plan uses the location's Weapon Search shape profile and placement sources. The live route uses the existing resource-replay objective and result type, keeps the required clear and final rewards, and suppresses weapon delivery. Preserve old authored ResourceReplay checkpoints.

Update the ordinary gate in the Expedition Session Subsystem, generated preflight and recorded-layout preparation, route binding, checkpoint objective verification and the existing Development weapon witness. Keep the same-card fallback route if generation fails. Verify the normal access, card text, result summary and Continue with fresh and pre-rollout ResourceReplay saves. [Step 30 behavior](../../../../../Docs/Technical/GeneratedWeaponSearches/LaunchAndCheckpoint.md)

## Required skills

- `girlsavior-expedition-content-validation` for saved Camp card references and generated shells.
- `girlsavior-expedition-world-assembly` for physical objective and gate wiring.
- `ue-serialization-savegames` for legacy and generated ResourceReplay checkpoints.
