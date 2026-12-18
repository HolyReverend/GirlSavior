# Technical documentation

> The goal for Camp and its expedition access is defined by the game design. The technical plans and execution records below retain their original scope. [Current design](../GameDesign/Mechanics/Expeditions/SeamlessTravel.md).

For the planned same-world Camp and expedition flow, start with [Seamless expedition transitions](SeamlessExpeditions/ImplementationPlan.md). The feature records below also document the current and earlier Table-based flow. [Archived design](../../Archive/OldDocs/Expeditions/TableDeparture/README.md)

Start with [current architecture](Architecture.md) for shared contracts, [implementation rules](ImplementationRules.md) for Unreal work, and [implementation lessons](ImplementationLessons.md) for known pitfalls. The [roadmap](DevelopmentRoadmap.md) owns delivery scope and order. The [game design index](../GameDesign/GameDesign.md) leads to player-facing rules.

## Feature plans and evidence

[Steps 54–62](Roadmap/SeamlessExpeditions.md) · [Save reset and test inventory](SeamlessExpeditions/ResetAndTests.md) · [World transitions](SeamlessExpeditions/World.md)

Each plan links to its implementation details and checks. Use dated execution records for prior results and the [open-item index](../OpenItems/Index.md) for pending verification.

| Feature | Plan or entry point |
| --- | --- |
| Player movement, camera, aiming, shooting, dash | [Prototype 1 plan](Prototype%231/ImplementationPlan.md) |
| Damage, ordinary enemies, waves, combat feedback | [Combat prototype](CombatPrototype/ImplementationPlan.md) |
| Camp blockout, preparation, travel | [Camp prototype](CampPrototype/ImplementationPlan.md) |
| Weapon data, slots, combat, and HUD | [Weapons](Weapons/ImplementationPlan.md) |
| Mission cards, authored weapon routes, extraction | [Weapon expeditions](WeaponExpeditions/ImplementationPlan.md) |
| Campaign persistence, import, recovery, resume | [Save system](SaveSystem/ImplementationPlan.md) |
| Material catalog, caches, expedition bag, loot feed | [Expedition loot](ExpeditionLoot/ImplementationPlan.md) |
| Return, campaign settlement, and results | [Expedition settlement](ExpeditionSettlement/ImplementationPlan.md) |
| Support slots, six abilities, HUD, and cues | [Heroine support](HeroineSupport/ImplementationPlan.md) |
| Portal, evacuation, rescue award, Liora map | [Heroine rescue](HeroineRescue/ImplementationPlan.md) |
| Wave pressure in Liora's rescue and combat cues | [Expedition combat](ExpeditionCombat/ImplementationPlan.md) |
| Torch, timed refuge, protection against live threats | [Torch and campfires](TorchAndCampfires/ImplementationPlan.md) |
| Rank-0 support in mixed combat | [Mixed combat support](MixedCombatSupport/ImplementationPlan.md) |
| Campfire cards and temporary active effects | [Expedition upgrades](ExpeditionUpgrades/ImplementationPlan.md) |
| Stonebreaker, repeatable Hunt, and elite rewards | [Elite Hunt](EliteHunt/ImplementationPlan.md) |
| Openings, graybox joins, and shared gates | [Expedition room connections](ExpeditionRoomConnections/ImplementationPlan.md) |
| Fixed two-branch rescue and retreat | [Fixed two-branch rescue](FixedTwoBranchRescue/ImplementationPlan.md) |
| Mixed room sizes across generated Table expeditions | [Expedition room formation](ExpeditionRoomFormation/ImplementationPlan.md) |
| Finite encounter groups and comparable route workload | [Step 37 implementation plan](ExpeditionEncounterRebalance/ImplementationPlan.md) |
| Abyss doors and gates | [Step 45 plan](AbyssDoors/ImplementationPlan.md) · [Verification record](AbyssDoors/Execution.md) |
| Procedural Abyss chests | [Step 46 plan](AbyssChests/ImplementationPlan.md) · [Verification record](AbyssChests/Execution.md) |
| Shared expedition puzzle placement | [Step 69 plan](ExpeditionPuzzlePlacement/ImplementationPlan.md) |
| Betraying Floor, tiers I–III | [Step 64 plan](BetrayingFloor/ImplementationPlan.md) · [Execution](BetrayingFloor/Execution.md) |
| Slippery Floor, tiers I–III | [Step 66 plan](SlipperyFloor/ImplementationPlan.md) · [Execution](SlipperyFloor/Execution.md) |
| Sticky Slime, tiers I–III | [Step 65 plan](StickySlime/ImplementationPlan.md) · [Execution](StickySlime/Execution.md) |
| Magic Shooting Gallery, tiers I–III | [Step 63 plan](MagicShootingGallery/ImplementationPlan.md) · [Execution](MagicShootingGallery/Execution.md) |
| Procedural cloth | [Motion, shading and Win64 comparison](ClothExperiment.md) |
| Magic Mirrors, tiers I–III | [Step 53 plan](MagicMirrors/ImplementationPlan.md) · [Execution](MagicMirrors/Execution.md) |
| Musical Plates, tiers I–III | [Step 52 plan](MusicalPlates/ImplementationPlan.md) · [Execution](MusicalPlates/Execution.md) |
| Three Chests, tier I | [Step 51 plan](ThreeChests/ImplementationPlan.md) · [Execution](ThreeChests/Execution.md) |
| Capricious Door, tier I | [Step 50 plan](CapriciousDoor/ImplementationPlan.md) · [Execution](CapriciousDoor/Execution.md) |
| Runaway Key, tier I | [Step 49 plan](RunawayKey/ImplementationPlan.md) · [Execution](RunawayKey/Execution.md) |
| Procedural art for playable expedition puzzles | [Step 47 plan](PuzzleVisuals/ImplementationPlan.md) · [Verification record](PuzzleVisuals/Execution.md) |
| Small expedition campfire, animated fire and protection outline | [Step 48 plan](SmallCampfire/ImplementationPlan.md) · [Verification record](SmallCampfire/Execution.md) |
| Abyss walls | [Step 44 plan](AbyssWalls/ImplementationPlan.md) · [Verification record](AbyssWalls/Execution.md) |
| Abyss floor and threshold | [Step 43 plan](AbyssFloor/ImplementationPlan.md) · [Verification record](AbyssFloor/Execution.md) |
| Procedural generation at the Table, route checks and exact Continue | [Steps 38–42 implementation plan](RuntimeExpeditionGeneration/ImplementationPlan.md) · [Active cards and catalogs](Architecture/EntryPoints.md#table-catalogs) · [Cleanup and verification](RuntimeExpeditionGeneration/Execution.md#catalog-consolidation-13-december-2026) · [Checkpoint contract](RuntimeExpeditionGeneration/CheckpointAndContinue.md) |
| Step 35 medium interaction rooms, metric grid and quiet junctions | [Medium expedition rooms](MediumExpeditionRooms/ImplementationPlan.md) |
| Step 34 small transitions, mixed-size fitting and entry checkpoints | [Small expedition rooms](SmallExpeditionRooms/ImplementationPlan.md) |
| Expedition type profiles, new departures and versioned tuning | [Step 26 implementation](ExpeditionTypeProfiles/ImplementationPlan.md) |
| Fixed test card, separate campaign state, and cook policy | [Step 27 implementation](FixedTestExpedition/ImplementationPlan.md) |
| Card launch policies, authored teaching, and standard generation | [Step 28 implementation](StandardExpeditionLaunch/ImplementationPlan.md) |
| Return signs, puzzle runtime and selector integration | [Expedition puzzles](ExpeditionPuzzles/ImplementationPlan.md) |
| Experience, Camp purchases, permanent combat stats | [Hero and weapon progression](HeroWeaponProgression/ImplementationPlan.md) |
| Active expedition checkpoint capture and restart | [Expedition checkpoints](ExpeditionCheckpoints/ImplementationPlan.md) |
| Repeatable two-cache mission, retreat and construction loot | [Resource Gathering](ResourceGathering/ImplementationPlan.md) |
| Generated Gathering, request pickup and regional rollout | [Step 29 implementation](GeneratedResourceGathering/ImplementationPlan.md) |
| Generated shotgun and rifle searches, authored resource replays | [Step 30 implementation](GeneratedWeaponSearches/ImplementationPlan.md) |
| Generated Hunt, reserved Stonebreaker arena and exact Continue | [Step 31 implementation](GeneratedHunt/ImplementationPlan.md) |
| Generated Borderland Reconnaissance and the Table rollout matrix | [Step 32 implementation](GeneratedReconnaissance/ImplementationPlan.md) |
| First Camp construction purchases and verified warehouse spending | [Camp construction](CampConstruction/ImplementationPlan.md) |
| Table II, Reconnaissance landmarks and region access | [Regions and Reconnaissance](RegionsAndReconnaissance/ImplementationPlan.md) |
| Liora's Campfire introduction, dialogue and scene resume | [Visual novel mode](VisualNovel/ImplementationPlan.md) |
| Liora's trust, scene availability, Stories and saved relationship outcomes | [Relationships](Relationships/ImplementationPlan.md) |
| Liora's copper ring, personal request, and purchased support ranks | [Personal requests and support ranks](PersonalRequests/ImplementationPlan.md) |
| Main menu, pause, campaign Continue and shared settings | [Game menus](GameMenus/ImplementationPlan.md) |
| Interior asset production and proposed runtime integration | [Asset production](ExpeditionInteriors/AssetProduction.md) · [Runtime integration](ExpeditionInteriors/RuntimeIntegration.md) |
| Torch and campfire lighting, graphics measurements, and asset intake | [Lighting baseline](LightingBaseline.md) · [Graphics performance acceptance](GraphicsPerformanceAcceptance.md) |
| Native C++ inventory, refactoring, and verification | [December 6 codebase audit](CodebaseAudit20261206.md) |
| In-game console controls | [Gameplay cheats](Cheats.md) |
