# Entry points and assets

Saved maps, base classes and shared asset bindings. [Current project architecture](../Architecture.md)

## Demo and shared Blueprints

`Config/DefaultEngine.ini` opens `/Game/Maps/Demo` for both editor and game. The map overrides the GameMode.

```text
Demo → BP_GameMode
       ├─ BP_Character → custom movement + AimComponent + FireComponent
       └─ BP_PlayerController
          ├─ IMC_Gameplay → IA_Move
          └─ BP_CameraManager → DA_CameraManager
```

Blueprints under `Content/Blueprints/Core/` and `Characters/` configure the matching native classes. Input lives in `Content/Input/`. `Content/Data/DataAssets/DA_CameraManager` is a `UGirlSaviorCameraSettings` asset holding shared camera tuning. `Demo` also places native Room Bounds, a foreground occluder, a warning fixture, and the Stage 4 target/wall/safe-area lane. `BP_TestProjectile` provides a collision-free sphere visual and Blueprint impact cues; `BP_TestTarget` composes a blocking mesh and damage receiver; `BP_SafeArea` adds a floor marker to the native trigger.

`BP_Character` assigns `Content/Data/DataAssets/Combat/DA_PrototypeDash` to its movement component.

`DefaultEngine.ini` redirects the old native names of `GirlSaviorGameMode`, `GirlSaviorForegroundOccluder`, and `GirlSaviorCampDefinition` so Unreal can load packages saved before the rename. The saved maps and Blueprint defaults reference the new Blueprint packages directly. The `PrototypeWarningFixture` class and Blueprint serve the camera tests.

## Direct combat fixtures

`/Game/Maps/TestMaps/CombatPrototype` uses `BP_CombatGameMode` and `BP_CombatCharacter`, which inherit the Demo controls and camera. The combat Blueprint assigns `DA_HeroCombatPrototype` and enables expedition firing with `/Game/Data/DataTables/Weapons/DT_Weapons`. The `Pistol` row references `BP_CombatPistolProjectile`. The safe pocket opens onto the Pursuer arena, with a health target and the exit. Three rooms through the north doorway contain a Shooter, a Charger, and one of each together. The five enemies reference explicit fixture bounds and role Data Assets. The Shooter definition supplies `BP_EnemyProjectile`. Saved navmesh connects the four rooms.

`/Game/Maps/TestMaps/CombatPrototypeRoute` uses the same pawn and combat assets. It starts in the safe pocket and continues through the Pursuer, Shooter, Charger, Quiet, and Mixed rooms to the exit. The encounter assigns `DA_CombatWaveSettings`, the five `DA_WaveProfile_*` assets through room references, and the three CP2 enemy classes as the spawn roster. Entrances supply exact capsule-center transforms. The route stores baked open-floor navigation with dynamic modifiers for the test door. `BP_CombatFeedbackPresenter` connects the encounter to body and weapon presentation, audio, `BP_CombatWarning`, `WBP_CombatHUD`, and `WBP_CombatOutcome`.

`/Game/Maps/TestMaps/ExpeditionRoomConnections` is the directly launched Step 12 fixture. Three placements reuse two room definitions. An open arch and a turned join with one shared gate connect the rooms. The map uses the shared combat GameMode, camera, Torch and one placed Pursuer. `AGirlSaviorRoomConnectionLayout` binds the rooms and inserts against `DA_ExpeditionRoomConnectionStandard`. The map-local Development gate binds G, checks doorway occupancy before closing and reuses the native door's collision and dynamic navigation modifier. [Layout validation](../ExpeditionRoomConnections/LayoutValidation.md) · [Map authoring](../ExpeditionRoomConnections/UnrealAuthoring.md)

For the room connection probe and the separate Table regression, use [12D acceptance](../ExpeditionRoomConnections/Acceptance.md).

`/Game/Maps/TestMaps/StonebreakerArena` and `StonebreakerMixedArena` are Editor combat fixtures. They use `BP_EnemyStonebreaker` and `DA_EnemyStonebreaker`. The attack component locks clipped floor geometry at preparation, applies direct slab damage or one swept floor-hazard contact per crest, and holds the encounter's shared dangerous-attack slot until the threat ends. The Stonebreaker controller stays inside its authored volume and walks back toward its initial position when the hero leaves. The mixed fixture places two Pursuers. Ordinary wave recipes still draw from the three ordinary roles. [Step 11A combat](../EliteHunt/Stonebreaker.md)

The expedition pawn uses `DA_ExpeditionTorchSettings`. The bound light and alternate preset are shared by direct combat and Camp-launched expeditions. [Torch runtime](../TorchAndCampfires/Torch.md)

## Main Menu

`/Game/Maps/MainMenu` uses `AGirlSaviorMainMenuGameMode` and `AGirlSaviorMainMenuPlayerController`. It loads the authored Camp definition and presents verified campaign destinations. The map is on the Win64 cook list. [Destination admission](../GameMenus/CampaignAndContinue.md#destination-admission)

## Camp and Expedition Table

`/Game/Maps/TestMaps/CampPrototype` uses `BP_CampGameMode`, the shared `BP_Character` and `BP_CameraManager`, and `BP_CampPlayerController` with `IMC_Camp`. The walkable floor contains the expedition table, three heroine placeholders, a campfire, workshop, shelter site and one camera room bounds actor. The table assigns `/Game/Data/DataAssets/Camp/DA_CampPrototype` and binds its survey detail actors and `BP_LivingShelterSite` in the saved level. The Buildings tab is part of the existing `WBP_CampPreparation` native layout. [Camp scene](../CampPrototype/CampScene.md) · [Construction presentation](../CampConstruction/TableAndCamp.md)

`DA_CampPrototype` owns the ordered roster and references `DA_ExpeditionCatalog`. The heroine assets provide portraits, active and passive skill references. The Table uses `WBP_CampPreparation` with `WBP_ExpeditionCard`. The campaign query gates support cards, Camp actors and their attached visual actors. Development probes can provide rescued IDs through an isolated campaign namespace. The saved `CombatPrototypeRoute` reference supports the legacy regression path. [Support selection](../HeroineSupport/SelectionAndTravel.md)

## Reconnaissance and neighboring Gathering

`DA_Expedition_ReconnaissanceBorderland` uses `DA_ExpeditionAssembly_ReconnaissanceBorderland` for eligible Table II departures from `Abyss.Start`. The generated shell `/Game/Maps/TestMaps/ReconnaissanceBorderlandGenerated` supplies the ward, exits and both saved landmark groups. The assembly places the early retreat before both landmarks and the final gate immediately after the second. The seven-room `/Game/Maps/TestMaps/ReconnaissanceBorderland` remains the authored fallback and destination for its saved runs. Both routes use the same landmark sources, confirmation feedback and map delivery contract. [Generated rooms and assets](../GeneratedReconnaissance/RoomsAndAuthoring.md) · [Authored route](../RegionsAndReconnaissance/RouteAndPresentation.md)

`DA_Expedition_ResourceGatheringBorderland` points to `/Game/Maps/TestMaps/ResourceGatheringBorderland`. The new mission shares the accepted Gathering room kit, cache definitions and tuning. Its world owns its own room, cache and gate actor references. Both maps are listed in `DefaultGame.ini` for cooking. [Camp and region presentation](../RegionsAndReconnaissance/CampAndRegions.md#20c--table-and-results)

## Liora rescue and weapon expeditions

The ordinary Table launches `/Game/Maps/TestMaps/RescueLiora` from `DA_Expedition_RescueLiora`. Arena `Supply.Storage` serves the `EvacuateHeroine` objective. The 13-room assembly uses the four `BP_RescueRoom*` templates and single native gate from the 13B draft. [Saved blockout](../FixedTwoBranchRescue/RoomLayout.md#13b-saved-blockout) · [Rescue gate, portal and cache bindings](../HeroineRescue/UnrealAuthoringAndInterface.md) · [Route cache and wave readback](../FixedTwoBranchRescue/EncountersAndRewards.md)

`DA_ExpeditionCatalog` references `DA_Expedition_SupplyVault` and `DA_Expedition_AbandonedGuardroom`. Each entry owns its card content, destination, three ordered room rules and reward weapon ID. `SupplyVault` rewards `Shotgun` and `AbandonedGuardroom` rewards `AssaultRifle`. Both `TestMaps` worlds use the shared combat GameMode, HUD and enemies, and bind a local route, gate, pickup and two exits. Both maps are listed in `DefaultGame.ini` for cooking. [Weapon expedition stages](../WeaponExpeditions/ImplementationPlan.md)

For new searches, `DA_ExpeditionAssembly_SupplyVault` and `DA_ExpeditionAssembly_AbandonedGuardroom` point to `SupplyVaultGenerated` and `AbandonedGuardroomGenerated`. Each shell has persistent card-specific encounter and interaction actors staged outside the assembly area until the runtime places them in the admitted route. All four weapon maps remain on the cook list. [Generated weapon content](../GeneratedWeaponSearches/RoomsAndContent.md)

Both weapon searches use `DA_CombatLoot_Weapon`. Liora uses `DA_CombatLoot_Support` and a fixed objective award. Both profiles use `DT_UpgradeMaterials`, including the two construction resources. [Combat material catalog](../ExpeditionLoot/Stage01-CombatMaterials.md) · [Rescue reward batch](../HeroineRescue/PersistenceAndLoot.md#configure-and-apply-the-bag-award)

`DA_LootCache_Final` supplies the weapon routes’ shared pool. The cache and pickup use distinct interaction volumes. [Cache placement, IDs and replay setup](../ExpeditionLoot/RepeatRuns.md#unreal-setup)

## Hunt and optional test missions

`DA_Expedition_HuntStonebreaker` uses `DA_ExpeditionAssembly_HuntStonebreaker` for new Table departures. The catalog offers two linear shapes per admitted length from 9 to 12 rooms. `/Game/Maps/TestMaps/HuntStonebreakerGenerated` supplies the placed Stonebreaker and its authored cover and floor markings, protected start, retreat point, two caches and final exit. Both Hunt maps are cooked. The five-room `HuntStonebreaker` remains the verified authored fallback and destination for its existing checkpoints. [Generated Hunt rooms](../GeneratedHunt/RoomsAndEncounters.md)

The Table and travel session check the active campaign's committed Liora rescue receipt. The route cross-checks its placed target reference, actor tag, role and arena. A credited kill commits the elite and objective awards to the run bag as one operation. Route completion opens the forward gate and enables the final cache and exit. The elite supplies the run's one upgrade check using the existing card queue and pause flow. Camp settles the Hunt through the campaign receipt with the marked target and objective count. [Hunt route](../EliteHunt/HuntRoute.md) · [Rewards and settlement](../EliteHunt/RewardsAndSettlement.md)

`-GirlSaviorSettlementTrial` adds `DA_Expedition_SettlementTrial` to the Table in Development. [Settlement fixture](../ExpeditionSettlement/ImplementationPlan.md)

## Expedition HUD and interaction assets

`BP_PlayerController` assigns `IMC_ExpeditionInteraction` to the possessed expedition hero. It contains `IA_CampInteract` on E and `IA_ShowExpeditionBag` on Tab. [Bag controls and widget](../ExpeditionLoot/Stage03-Bag.md) · [Loot feed](../ExpeditionLoot/Stage04-LootFeed.md) · [Heroine support stack](../HeroineSupport/Interface.md)
