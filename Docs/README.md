# Project documentation

Use this index when you need to find a document. Start with the file and section for the task. Follow a prerequisite or source link when you need a specific dependency, rule, or piece of evidence.

| Need | Read |
| --- | --- |
| Overall game concept | [Concept](GameDesign/ConceptDesign.md) |
| Heroine rescue design, authored altars, and evacuation rules | [Sacrifice Altars](GameDesign/Mechanics/Expeditions/HeroineRescue.md) |
| A specific gameplay mechanic | Choose it in the [game design index](GameDesign/GameDesign.md). |
| Art direction, asset and scene budgets, graphics presets, and performance acceptance | [Art direction and performance budget](GameDesign/ArtAndPerformance/README.md) |
| Gameplay audio, dungeon acoustics, Camp ambience, music, and playtest criteria | [Audio design](GameDesign/Mechanics/Audio/AudioDesign.md) |
| Visual novel reading, dialogue choices, scene progress, saves, and portrait staging | [Visual novel design](GameDesign/Mechanics/VisualNovel/VisualNovel.md) |
| Current implementation status of gameplay mechanics | [Mechanics checklist](GameDesign/MechanicsChecklist.md) |
| Open decisions, risks, and checks by topic | [Open-item index](OpenItems/Index.md) |
| Current code, asset wiring, and shared integration contracts | [Architecture](Technical/Architecture.md) |
| Direct Unreal implementation work | [Implementation rules](Technical/ImplementationRules.md) |
| Lessons for save changes, C++ ownership moves, and test fixtures | [Implementation lessons](Technical/ImplementationLessons.md) |
| Overall development order across prototype systems | [Technical development roadmap](Technical/DevelopmentRoadmap.md) |
| Liora's rescue, evacuation verification, objective rewards and return | [Heroine rescue plan](Technical/HeroineRescue/ImplementationPlan.md) |
| Prototype scope, stage order, or planned responsibilities | [Prototype 1 plan](Technical/Prototype%231/ImplementationPlan.md) |
| Playable combat route with ordinary enemies and waves | [Combat prototype plan](Technical/CombatPrototype/ImplementationPlan.md) |
| Wave pressure on Liora's rescue route and combat cue follow-up | [Expedition combat plan](Technical/ExpeditionCombat/ImplementationPlan.md) |
| Expedition Torch, an optional timed refuge and protection against live threats | [Torch and campfires plan](Technical/TorchAndCampfires/ImplementationPlan.md) |
| Step 10 campfire reward, temporary upgrade cards and active effects | [Expedition upgrades plan](Technical/ExpeditionUpgrades/ImplementationPlan.md) |
| Step 11 Stonebreaker, the repeatable Hunt, and elite rewards | [Elite Hunt plan](Technical/EliteHunt/ImplementationPlan.md) |
| Step 12 expedition room openings, graybox joins and shared gates | [Room connection plan](Technical/ExpeditionRoomConnections/ImplementationPlan.md) |
| Step 13 fixed two-branch Liora rescue, closed-gate retreat and final extraction | [Fixed two-branch rescue plan](Technical/FixedTwoBranchRescue/ImplementationPlan.md) |
| Step 14 launch budget, semi-random room assembly and layout reproduction | [Expedition room selection plan](Technical/ExpeditionRoomSelection/ImplementationPlan.md) |
| Step 15 return signage, first playable puzzles and selector integration | [Expedition puzzles plan](Technical/ExpeditionPuzzles/ImplementationPlan.md) |
| Step 16 experience, Camp purchases, permanent combat stats and launch budget | [Hero and weapon progression plan](Technical/HeroWeaponProgression/ImplementationPlan.md) |
| Step 17 active expedition checkpoint capture, reconstruction and restart | [Expedition checkpoints plan](Technical/ExpeditionCheckpoints/ImplementationPlan.md) |
| Walkable Camp, two-of-three skill preparation and the linked combat route | [Camp prototype plan](Technical/CampPrototype/ImplementationPlan.md) |
| Three playable weapons, slot selection at the Expedition Table and in-combat switching | [Weapon system plan](Technical/Weapons/ImplementationPlan.md) |
| Weapon searches, mission cards, authored routes, and extracting weapons into the Camp profile | [Weapon expeditions plan](Technical/WeaponExpeditions/ImplementationPlan.md) |
| Campaign persistence, weapon profile import, recovery, and resume | [Save system plan](Technical/SaveSystem/ImplementationPlan.md) |
| Expedition loot, material assets, caches, the run bag, and the loot feed | [Expedition loot plan](Technical/ExpeditionLoot/ImplementationPlan.md) |
| Expedition return, campaign settlement, and the Camp results modal | [Expedition settlement plan](Technical/ExpeditionSettlement/ImplementationPlan.md) |
| In-game console cheats | [Gameplay cheats](Technical/Cheats.md) |

## Prototype 1 technical tasks

| Task | Detailed document |
| --- | --- |
| Reproduce initial project preparation | [Stage 0](Technical/Prototype%231/Stage00-ProjectPreparation.md) |
| Movement and walking response | [Stage 1](Technical/Prototype%231/Stage01-CharacterMovement.md) |
| Camera framing, room bounds, and foreground fading | [Stage 2](Technical/Prototype%231/Stage02-GameplayCamera.md) |
| Mouse aiming and cursor/input contract | [Stage 3](Technical/Prototype%231/Stage03-CharacterAiming.md) |
| Implement shooting | [Stage 4](Technical/Prototype%231/Stage04-CharacterShooting.md) |
| Implement defensive dash | [Stage 5](Technical/Prototype%231/Stage05-DefensiveDash.md) |

## Combat prototype technical tasks

| Task | Detailed document |
| --- | --- |
| Set up the first fight, connect the systems, and accept the playable route | [Combat prototype implementation plan](Technical/CombatPrototype/ImplementationPlan.md) |
| Resolve hits, protection, health, barrier and death | [Damage system](Technical/CombatPrototype/DamageSystem.md) |
| Implement the Pursuer, Shooter and Charger | [Ordinary enemies](Technical/CombatPrototype/BasicEnemies.md) |
| Author entrances and handle reinforcement pressure | [Enemy waves](Technical/CombatPrototype/EnemyWaves.md) |
| Wire warnings, impacts, HUD feedback and the result overlay | [Combat feedback](Technical/CombatPrototype/CombatFeedback.md) |

## Camp prototype technical tasks

| Task | Detailed document |
| --- | --- |
| Build the walkable blockout and the preparation flow at the table | [Camp scene and preparation](Technical/CampPrototype/CampScene.md) |
| Author heroines, skill cards and configurable mechanic definitions | [Heroine and support skill data](Technical/CampPrototype/SupportSkills.md) |
| Transfer the confirmed skills, apply them in combat, and return to Camp | [Camp to expedition handoff](Technical/CampPrototype/ExpeditionHandoff.md) |

## Heroine support technical tasks

| Task | Detailed document |
| --- | --- |
| Implement and verify roadmap Step 5 | [Heroine support implementation plan](Technical/HeroineSupport/ImplementationPlan.md) |
| Verify rank-0 support in mixed combat for roadmap Step 9 | [Step 9 implementation plan](Technical/MixedCombatSupport/ImplementationPlan.md) · [Loadout comparison](Technical/MixedCombatSupport/Acceptance.md#comparison-sheet) |
| Define system ownership, data and runtime lifecycle | [Heroine support architecture](Technical/HeroineSupport/Architecture.md) |
| Gate access, edit two optional slots and carry them into an expedition | [Selection and travel](Technical/HeroineSupport/SelectionAndTravel.md) |
| Implement the six abilities and their combat hooks | [Heroine abilities](Technical/HeroineSupport/Abilities.md) |
| Present both abilities at the Table and in the expedition HUD | [Support cards](Technical/HeroineSupport/Interface.md) |
| Author and verify the in-world cues | [Support visual effects](Technical/HeroineSupport/VisualEffects.md) |

## Heroine rescue technical tasks

| Task | Detailed document |
| --- | --- |
| Implement the Step 6 improvements in order and verify the normal Camp flow | [Heroine rescue implementation plan](Technical/HeroineRescue/ImplementationPlan.md) |
| Bind the evacuation gate, advance the portal and arbitrate terminal requests | [Rescue route and objective state](Technical/HeroineRescue/RouteAndState.md) |
| Persist one rescue and apply its award through the bag and settlement | [Rescue persistence and loot](Technical/HeroineRescue/PersistenceAndLoot.md) |
| Wire the saved Liora map, Table, HUD and Camp results in Unreal | [Unreal authoring and interface](Technical/HeroineRescue/UnrealAuthoringAndInterface.md) |

## Weapon system technical tasks

| Task | Detailed document |
| --- | --- |
| Define firearm classes, lifetimes and integration boundaries | [Weapon architecture](Technical/Weapons/WeaponArchitecture.md) |
| Author shared weapon data, fire three distinct patterns, and switch slots | [Weapon data and combat](Technical/Weapons/WeaponDataAndCombat.md) |
| Edit and save slots at the table and carry a fixed set into the expedition | [Weapon selection and travel](Technical/Weapons/WeaponLoadout.md) |
| Show distinct shots, resolved impacts and the active weapon | [Weapon feedback and HUD](Technical/Weapons/WeaponFeedback.md) |

## Weapon expedition technical tasks

| Task | Detailed document |
| --- | --- |
| Define the catalog, Data Assets and trusted launch snapshot | [Expedition architecture](Technical/WeaponExpeditions/ExpeditionArchitecture.md) |
| Select an expedition from cards and prepare at the table | [Expedition Table cards](Technical/WeaponExpeditions/ExpeditionTable.md) |
| Assemble both three-room maps, collect and extract weapons | [Route and reward](Technical/WeaponExpeditions/RouteAndReward.md) |

`GameDesign/` owns concepts, mechanics, and game rules. `Technical/` owns roadmaps, implementation stages, technical architecture, and implementation details. Open the other branch only for a specific design decision or technical constraint the task needs.

Completed-stage checklists record their original delivery. Consult current architecture for shared contracts. Read dated execution and acceptance sections only when you need prior evidence; execute only the checks required for the current task.
