# Entry points and assets

The maps and Table bindings below describe the current implementation. [Seamless expedition transitions](../SeamlessExpeditions/ImplementationPlan.md) describes the live Camp entrances and same-world transition.

Saved maps, base classes and shared asset bindings. [Current project architecture](../Architecture.md)

## Demo and shared Blueprints

The [Rolling Boulder](../RollingBoulder/Execution.md) uses four straight-room variants in each generated mission. The [catalog script](../../../GirlSavior/Tests/AuthorRollingBoulder.py) installs the rows. [Material authoring](../../../GirlSavior/Tests/AuthorBoulderVisual68.py) embeds the [surface shader](../../../GirlSavior/Tests/RollingBoulder.ush) in `M_RollingBoulder`. The Traps cook directory supplies `MI_RollingBoulder` and [the wake material](../../../GirlSavior/Tests/AuthorBoulderWake68.py) `MI_BoulderWake`. The fitted route defines the cross-room axis. The wall installer cuts a backed aperture only on the start side and replaces the closed wall collision there. The encounter restores the active trap's attack slot before releasing combat.

`Config/DefaultEngine.ini` opens `/Game/Maps/Demo` for the editor and `/Game/Maps/MainMenu` for play. The map overrides the GameMode.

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

The Development cook also includes [SeamlessPassageProof](../../../GirlSavior/Content/Maps/TestMaps/SeamlessPassageProof.umap). Only this map creates the passage proof subsystem. It uses the combat pawn, its base Torch settings and dynamic navigation. A permanent 12 m gateway shares its rear opening with either the two gallery sections or a prior room. The map can be walked directly. The `-Passage54Walk` flag drives input, faults and capture for the [Step 54 proof](../SeamlessExpeditions/Execution.md).

`/Game/Maps/TestMaps/StonebreakerArena` and `StonebreakerMixedArena` are Editor combat fixtures. They use `BP_EnemyStonebreaker` and `DA_EnemyStonebreaker`. The attack component locks clipped floor geometry at preparation, applies direct slab damage or one swept floor-hazard contact per crest, and holds the encounter's shared dangerous-attack slot until the threat ends. The Stonebreaker controller stays inside its authored volume and walks back toward its initial position when the hero leaves. The mixed fixture places two Pursuers. Ordinary wave recipes still draw from the three ordinary roles. [Step 11A combat](../EliteHunt/Stonebreaker.md)

The expedition pawn uses `DA_ExpeditionTorchSettings`. The bound light and alternate preset are shared by direct combat and Camp-launched expeditions. [Torch runtime](../TorchAndCampfires/Torch.md)

## Main Menu

`/Game/Maps/MainMenu` uses `AGirlSaviorMainMenuGameMode` and `AGirlSaviorMainMenuPlayerController`. It loads the authored Camp definition and presents verified campaign destinations. The map is on the Win64 cook list. [Destination admission](../GameMenus/CampaignAndContinue.md#destination-admission)

## Camp and Expedition Table

MainMenu opens `/Game/Maps/SeamlessWorld` for the campaign. Its GameMode starts one Camp controller and one shared character over the streamed `SeamlessCamp` floor. The persistent world owns the galleries, gate collision and camera. The Table saves preparation. The [four physical entrances](../Roadmap/CampPlatform70.md) supersede the seven actors in [Step 60](../SeamlessExpeditions/Execution60.md). Each outward crossing resolves one mission against its actual location. Weapon locations change to resource replay on delivery. The roster selects the matching shell under /Game/Maps/Passages. The new shell maps are on the normal cook list. Explicit generated TestMaps cook entries are scoped to Development. Their original soft identities are retained for existing E1 records. The streamed GatheringShell contains route and encounter owners and a ward-relative marker. It receives a projected procedural plan. The initial visit is committed only on entering the safe ward. The 50-room Liora control is an isolated Development check. The [Step 58 early gateway](../SeamlessExpeditions/Execution58.md) suspends an incomplete Gathering run and returns the hero to Camp. The same physical entrance restores the prior route and binds the previous room behind the hero. [Step 59](../SeamlessExpeditions/Execution59.md) selects the same world from the saved MainMenu map for ordinary play. The stored CampMap on DA_CampPrototype remains available to isolated fixtures. A live return uses the original entrance in the same world. A cold start recreates Camp at the approach or rebinds the active marker from the stored plan. Camp orientation stays fixed across both corridor directions.

[Camp objects](../Roadmap/CampObjects.md#implementation-and-review) use the saved `CampObjectsV1` tag on the Table, shelter, two stations and ember light. The four actor roots generate their own parts at component initialization. Table → shelter remains an explicit map reference. The controller applies committed levels on mount and on purchase. Only successful New Game travel supplies the one-shot `CampIgnition` option.

The isolated test map `/Game/Maps/TestMaps/CampPrototype` uses `BP_CampGameMode`, the shared `BP_Character` and `BP_CameraManager`, and `BP_CampPlayerController` with `IMC_Camp`. The walkable floor contains the expedition table, three heroine placeholders, a campfire, workshop, shelter site and one camera room bounds actor. The table assigns `/Game/Data/DataAssets/Camp/DA_CampPrototype` and binds its survey detail actors and `BP_LivingShelterSite` in the saved level. The Buildings tab is part of the existing `WBP_CampPreparation` native layout. [Camp scene](../CampPrototype/CampScene.md) · [Construction presentation](../CampConstruction/TableAndCamp.md)

`DA_CampPrototype` owns the ordered roster and references `DA_ExpeditionCatalog`. The heroine assets provide portraits, active and passive skill references. The Table uses `WBP_CampPreparation` with `WBP_ExpeditionCard`. The campaign query gates support cards, Camp actors and their attached visual actors. Development probes can provide rescued IDs through an isolated campaign namespace. The saved `CombatPrototypeRoute` reference supports the legacy regression path. [Support selection](../HeroineSupport/SelectionAndTravel.md)

## Table catalogs

Start at `DA_CampPrototype → DA_ExpeditionCatalog → DA_Expedition_<mission>`. Open the mission in `/Game/Data/DataAssets/Expeditions`. Its Launch Policy → Generation holds room budgets, replay settings, module templates, variants, standard and revision. Objectives, unlocks, support and rewards are on the same asset. The top-level directory asset controls membership and ordering. The five shared type profiles still own common tuning.

[Door bindings](../../../GirlSavior/Source/GirlSavior/Expeditions/Passages/GirlSaviorEntranceRoster.h) select the stream. Each shell route points back to its mission with `GeneratedMission`. The two TestMaps references have different roles. The card's DestinationMap is the authored fixture. Generation's DestinationMap is the saved identity required by E1 and legacy generation tests. Neither chooses the live stream. The [route generator](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorMissionRouteGenerator.cpp) maps the former assembly package keys to the nested generation objects. Keep those keys stable.

| Mission | DA_Expedition_ suffix | Live map in /Game/Maps/Passages |
| --- | --- | --- |
| Rescue.Liora | RescueLiora | LioraShell |
| Hunt.Stonebreaker | HuntStonebreaker | HuntShell |
| Reconnaissance.Borderland | ReconnaissanceBorderland | ReconShell |
| ResourceGathering.Weapon | ResourceGathering | GatheringShell |
| ResourceGathering.Borderland | ResourceGatheringBorderland | BorderlandShell |
| WeaponSearch.Shotgun | SupplyVault | VaultShell |
| WeaponSearch.AssaultRifle | AbandonedGuardroom | GuardroomShell |

An owned weapon uses the same location's replay settings. [Migration and verification](../SeamlessExpeditions/Refactor.md)

### Generated stone floors

The Floor components on the 16 `BP_RescueRoom*` modules reference `/Game/Art/Materials/Expeditions/MI_AbyssFloor`, a [constant instance](../AbyssFloor/Stone.md#making-variants) of `M_AbyssFloor`. The current seven catalogs select ten of those classes. After spawning each module, the layout materializer passes its rotated dimensions, active sides, opening width and layout seed to `TryConfigureStoneFloor`. The material reads the [component data](../AbyssFloor/Assembly.md) without a dynamic instance or extra geometry. The [collapsing floor](../BetrayingFloor/ImplementationPlan.md) replaces the slab with simple supports and a concealed surface using the same room material and placement data. Legacy records retain their 18 m module frame. New 24 m variants follow directed connections. A turn offsets the opening to the shortcut midpoint. [Graph source and authoring](../AbyssFloor/Stone.md)

[Slippery Floor](../SlipperyFloor/Rooms.md) adds five rows per generated mission using [catalog authoring](../../../GirlSavior/Tests/AuthorSlipperyFloor.py). The native actor builds on the same slab. The Traps cook directory supplies /Game/Art/Materials/Expeditions/Traps/MI_SlipperyFloor from the [material script](../../../GirlSavior/Tests/AuthorSlipMaterial.py).

[Sticky Slime](../StickySlime/Routes.md) leaves that floor intact. The seven catalogs include I and II with and without a trial and III with a finite Pursuer group. The generated overlay reads `/Game/Art/Materials/Expeditions/Puzzles/MI_StickySlime` under the existing puzzle cook directory. [Catalog authoring](../../../GirlSavior/Tests/AuthorStickySlime.py) · [Material authoring](../../../GirlSavior/Tests/AuthorSlimeMaterial.py)

### Procedural puzzle props

[Magic Mirrors](../MagicMirrors/ImplementationPlan.md) uses the generated room actor, the shared puzzle cache and the existing entrance sign at each opening. [AuthorMirrors53.py](../../../GirlSavior/Tests/AuthorMirrors53.py) extends the seven assembly catalogs. [AuthorMirrorFinishes53.py](../../../GirlSavior/Tests/AuthorMirrorFinishes53.py) maintains MI_MirrorSurface, MI_MirrorSilver, MI_MirrorBeam and MI_MirrorCue in `/Game/Art/Materials/Expeditions/Puzzles`. The two custom graphs embed [silver](../../../GirlSavior/Tests/MirrorSilver53.ush) and [beam](../../../GirlSavior/Tests/MirrorBeam53.ush) code. The click and chime reuse SW_ThreeChests_Click and SW_PlatesSolved.

[Musical Plates](../MusicalPlates/ImplementationPlan.md) uses `BP_Puzzle_MusicalPlates`, `DA_LootCache_MusicalPlates` and the three definitions under `/Game/Data/DataAssets/Expeditions/Puzzles/DA_Puzzle_MusicalPlates_{I,II,III}`. [AuthorMusicalPlates52.py](../../../GirlSavior/Tests/AuthorMusicalPlates52.py) adds three compact choir layouts with a central walking bypass in the seven Table catalogs with `-WriteMusicalPlates52`. Reopen without the switch for readback. The existing note, miss and chord references are shared. The isolated authored side map also accepts `SideII`. All three new rows opt into world-oriented puzzle offsets. The former I and III assignments remain in the catalogs for Continue. The actual room and landing still rotate. The keyboard supplies Show and its right ornament supplies Hint on both saved and generated maps. [Musical instances](../MusicalPlates/Presentation.md#materials-and-silhouette) provide the finish and live cue parents. [Frame and clearance](../MusicalPlates/Admission.md#catalogs)

[Capricious Door I](../CapriciousDoor/Runtime.md) uses the Hunt catalog's original `DA_Puzzle_CapriciousDoor_Vase_I`, `BP_Puzzle_CapriciousDoor` and `DA_LootCache_CapriciousDoor` for both requests. The native definition supplies the second request and hint. The medium straight layout places the procedural bust or marked pot at the same floor anchor. The [directed footprint inlay](../CapriciousDoor/Presentation.md#footprint-material) uses a separate cooked M_CapriciousFootprint in the puzzle material folder. The Blueprint and map remain shared.

The generation recipe in `DA_Expedition_HuntStonebreaker` also references `/Game/Data/DataAssets/Expeditions/Puzzles/DA_Puzzle_RunawayKey_I` with its two sound waves. [AuthorRunawayKey.py](../../../GirlSavior/Tests/AuthorRunawayKey.py) appends the single east-facing medium-room variant with `-WriteRunawayKey` and verifies the saved catalog without that flag. Its native actor uses the shared puzzle surface, lock and moving catch anchors and a separate `DA_LootCache_RunawayKey` with the shared puzzle chest style. [Step 49](../RunawayKey/ImplementationPlan.md)

The runtime module builds the puzzle shapes at their existing interaction anchors. Its shared `/Game/Art/Materials/Expeditions/Puzzles/M_AbyssPuzzleSurface` reads vertex color, mesh-local face coordinates and a stable seed. The packaging settings include the puzzle material directory for the native runtime lookup. The editor authoring source is [AuthorPuzzleSurface.py](../../../GirlSavior/Tests/AuthorPuzzleSurface.py). [Runtime bindings](../PuzzleVisuals/Binding.md)

### Small expedition campfire

The placed and dynamically spawned `/Game/Blueprints/Expeditions/BP_ExpeditionCampfire` use the same native presentation. The cook includes `/Game/Art/Materials/Expeditions/Campfire` for M_AbyssHearth, M_AbyssFlame and M_AbyssWard. [AuthorSmallCampfire.py](../../../GirlSavior/Tests/AuthorSmallCampfire.py) writes and checks the graphs. The actor reuses the saved light, audio and marker components. [Phase projection](../SmallCampfire/Integration.md)

### Generated stone walls

The room module constructor references `/Game/Art/Materials/Expeditions/MI_AbyssWall`, an editable instance of `M_AbyssWall`. The [authoring script](../../../GirlSavior/Tests/AuthorAbyssWall.py) embeds the [surface shader](../../../GirlSavior/Tests/AbyssWall.ush). The materializer installs four local procedural sides after slab or trap setup. The accepted floor owns the sill. The room owns the plinth, pilasters, arches and relief. A capped opening retains its physical insert and shows a solid blind bay. Authored wall visuals remain available if the kit fails the exact size and piece checks. [Assembly contract](../AbyssWalls/Assembly.md)

Each generated gate takes `MI_AbyssDoor` from the first module. The [authoring script](../../../GirlSavior/Tests/AuthorAbyssDoor.py) embeds the [finish](../../../GirlSavior/Tests/AbyssDoor.ush), shadow mask and local slide in `M_AbyssDoor`. Wall and gate authoring share the [relief graph](../../../GirlSavior/Tests/AbyssSurfaceRelief.py). A single procedural section includes both faces and the fixed trim. The door retains its [fallback cube](../AbyssWalls/Surface.md#closed-panel) with `MI_AbyssClosedPanel` if installation fails. [Gate lifecycle](../AbyssDoors/Integration.md)

### Editing generation settings

| What to change | Where to edit |
| --- | --- |
| Shared growth across all seven cards | `DA_ExpeditionCatalog → Route Size`. Starting Room Count defaults to 16. Shared Room Limit defaults to 50. Length Ratio Percent defaults to 150, so Gathering receives two thirds of the Rescue budget before rounding and feasibility checks. |
| Per-card size, path bounds, detour and supply options | The assembly catalog above, under `Table Settings` or `Replay Settings`. The latter applies to owned weapon locations. Free room weights on these replays come from the Gathering type profile. The mission retains the weapon location’s linear topology, fixed objective bindings and checkpoint identity. Mini Boss Percent defaults to 25 among combat endpoints. Required Encounter Points defaults to 3 and affects load reporting only. |
| Enemy difficulty, eligible room weights and repeat penalty | The matching `DA_ExpeditionType_*` profile. The original pocket and length fields are hidden and retained for snapshot compatibility. |

Validate the parent catalog after editing a card. It checks that every location and both replays have a feasible physical budget. Then launch the changed card at minimum and maximum levels. The generator still checks physical fit. Continue uses the recorded route. The size formula, relative type ranks, dead-end and hearth thresholds, and placement search limits remain in C++. [Design formulas](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md#progression-room-count) · [Verification](../RuntimeExpeditionGeneration/Execution.md#generation-refactor)

## Reconnaissance and neighboring Gathering

Reconnaissance starts in `Abyss.Start` at Table II. The generated shell supplies both saved landmark groups. The early retreat precedes both landmarks and the final gate follows the second. [Landmark sources](../RegionsAndReconnaissance/RouteAndPresentation.md)

Borderland Gathering shares the room kit and cache definitions with Starting Gathering. Its shell owns the regional interaction actors. [Camp and region presentation](../RegionsAndReconnaissance/CampAndRegions.md#20c--table-and-results)

## Expedition chest appearance

`/Game/Blueprints/Expeditions/Loot/BP_ExpeditionLootCache` inherits the native reference to `/Game/Art/Materials/Expeditions/Loot/MI_AbyssChest`. Set Chest Style on the reward definition. The first marked Gathering target uses Supply. Both the shared and optional final Gathering caches use Expedition. A guarded side reward uses Sealed because its definition is shared with puzzle rewards. The elite reward remains hidden. The [Three Chests](../ThreeChests/Runtime.md) indicators have no reward definition. The separate niche reward uses Supply and its own prompt while retaining the shared puzzle award source. The generated kit loads `/Game/Data/DataAssets/Expeditions/Puzzles/DA_ThreeChestsSounds` for the boot, mimic and seal one-shots. [Role table](../AbyssChests/Binding.md#authored-data)

Run [AuthorAbyssChest.py](../../../GirlSavior/Tests/AuthorAbyssChest.py) in the editor Python commandlet with `GS_CHEST_MODE=Material` to update the shared graph from [AbyssChest.ush](../../../GirlSavior/Tests/AbyssChest.ush) and [AbyssSurfaceRelief.py](../../../GirlSavior/Tests/AbyssSurfaceRelief.py). Use `Styles` only to apply the role table. The default mode checks saved data and the material without writing. The actor checks the [instance on both parts](../AbyssChests/Binding.md#instance-verification) when reusing the mesh.

## Liora rescue and weapon expeditions

The first Liora rescue uses the same generator as later departures. The three ordered teaching encounters use stable IDs. The authored rescue, fixed puzzle worlds and separate Development test expedition retain their own actor bindings. [Rescue bindings](../HeroineRescue/UnrealAuthoringAndInterface.md) · [Fixed test expedition](../FixedTestExpedition/ImplementationPlan.md)

`DA_ExpeditionCatalog` references `DA_Expedition_SupplyVault` and `DA_Expedition_AbandonedGuardroom`. Each entry owns its card content, destination, three ordered room rules and reward weapon ID. `SupplyVault` rewards `Shotgun` and `AbandonedGuardroom` rewards `AssaultRifle`. Both `TestMaps` worlds use the shared combat GameMode, HUD and enemies, and bind a local route, gate, pickup and two exits. Both maps are listed in `DefaultGame.ini` for cooking. [Weapon expedition stages](../WeaponExpeditions/ImplementationPlan.md)

The generated locations bind each encounter, pickup and exit to its admitted room. The catalog supplies the mandatory encounter ID for both first visits and resource replays. The authored and generated maps remain on the cook list. [Generated weapon content](../GeneratedWeaponSearches/RoomsAndContent.md)

Both weapon searches use `DA_CombatLoot_Weapon`. Liora uses `DA_CombatLoot_Support` and a fixed objective award. Both profiles use `DT_UpgradeMaterials`, including the two construction resources. [Combat material catalog](../ExpeditionLoot/Stage01-CombatMaterials.md) · [Rescue reward batch](../HeroineRescue/PersistenceAndLoot.md#configure-and-apply-the-bag-award)

`DA_LootCache_Final` supplies the weapon routes’ shared pool. The cache and pickup use distinct interaction volumes. [Cache placement, IDs and replay setup](../ExpeditionLoot/RepeatRuns.md#unreal-setup)

## Hunt and optional test missions

The generated Hunt shell supplies Stonebreaker, cover, floor markings, protected start, retreat point, two caches and final exit. Both Hunt maps are cooked. [Generated Hunt rooms](../GeneratedHunt/RoomsAndEncounters.md)

The Table and travel session check the active campaign's committed Liora rescue receipt. The route cross-checks its placed target reference, actor tag, role and arena. A credited kill commits the elite and objective awards to the run bag as one operation. Route completion opens the forward gate and enables the final cache and exit. The elite supplies the run's one upgrade check using the existing card queue and pause flow. Camp settles the Hunt through the campaign receipt with the marked target and objective count. [Hunt route](../EliteHunt/HuntRoute.md) · [Rewards and settlement](../EliteHunt/RewardsAndSettlement.md)

`-GirlSaviorSettlementTrial` adds `DA_Expedition_SettlementTrial` to the Table in Development. [Settlement fixture](../ExpeditionSettlement/ImplementationPlan.md)

## Expedition HUD and interaction assets

`BP_PlayerController` assigns `IMC_ExpeditionInteraction` to the possessed expedition hero. It contains `IA_CampInteract` on E and `IA_ShowExpeditionBag` on Tab. [Bag controls and widget](../ExpeditionLoot/Stage03-Bag.md) · [Loot feed](../ExpeditionLoot/Stage04-LootFeed.md) · [Heroine support stack](../HeroineSupport/Interface.md)
