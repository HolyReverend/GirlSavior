# Playable baseline

Steps 1–23 establish the current playable routes. For technical details, use the system owner and its dated acceptance record. [Roadmap](../DevelopmentRoadmap.md)

## Starting point

- Demo provides movement, mouse aiming, the room-aware camera and the dash. The combat prototype adds damage, three ordinary enemy roles, a five-room wave route, combat cues and a HUD. Use these systems as the starting point for new expeditions. [Prototype 1](../Prototype%231/ImplementationPlan.md) · [Combat prototype](../CombatPrototype/ImplementationPlan.md)
- The walkable Camp has the Expedition Table, playable weapon and support preparation, and a working Camp → expedition → Camp flow. The current clean campaign can start Liora's rescue with empty support. First-visit readability remains open. [Camp acceptance](../CampPrototype/Acceptance.md) · [Rescue and support](../HeroineSupport/ImplementationPlan.md#rescue-and-niagara-follow-up--2026-11-29)
- The pistol, shotgun and assault rifle are playable. Three ordered weapon slots can be edited in Camp, switched with `1–3` during an expedition and restored after restart. The W4 packaged test used a provisioned weapon profile. [Weapon acceptance](../Weapons/ImplementationPlan.md#w4-execution-record--2026-11-27)
- Weapon expeditions E1–E3 added both weapon searches to the Table. The E3 Win64 Development run verified both extractions and restored both unlocks and the confirmed slot order after restart. This is the starting point for the shared save system. [E3 results](../WeaponExpeditions/ImplementationPlan.md#e3-execution-record--2026-11-28)

## A. Expedition rewards and the first rescue

| Step | Delivered scope | Evidence |
| --- | --- | --- |
| 1 | Both weapon searches playable through the Table. | [E3 packaged extraction and restart](../WeaponExpeditions/ImplementationPlan.md#e3-execution-record--2026-11-28) |
| 2 | Campaign save foundation verified, including persistent PIE sessions. | [S3 migration and restart](../SaveSystem/Acceptance.md#s3-execution-record--2026-11-29) · [PIE behavior](../SaveSystem/Acceptance.md#persistent-sessions-and-deferred-reset--2026-11-29) |
| 3 | Combat materials, chests, repeat weapon routes, bag and loot feed verified. | [L1–L4 evidence](../ExpeditionLoot/ImplementationPlan.md#acceptance-and-evidence) · [Repeat runs](../ExpeditionLoot/RepeatRuns.md) |
| 4 | Shared expedition settlement and Camp results accepted. | [Settlement record](../ExpeditionSettlement/ImplementationPlan.md#execution-record--2026-11-29) · [Further results checks](../../OpenItems/GS-025-ExpeditionResultsPlaytest.md) |
| 5 | Rank-0 heroine selection and support playable. | [Empty, single and paired support](../HeroineSupport/ImplementationPlan.md#rescue-and-niagara-follow-up--2026-11-29) · [Readability playtest](../../OpenItems/GS-018-HeroineSupportPlaytest.md) |
| 6 | Liora rescue through the normal Table accepted. | [6D integrated evidence](../HeroineRescue/Acceptance.md#6d-execution-record--2026-11-30) · [Player acceptance](../HeroineRescue/Acceptance.md#user-acceptance--2026-12-01) |

**Baseline regression.** From a clean profile, find and extract a weapon, rescue Liora and select her support for a later expedition. Keep the early exit and defeat cases in the regression pass. First-visit readability and the full pace of the rescue remain playtest checks.

### Campaign save design and rollout

Keep one versioned campaign model for permanent Camp progress, the active expedition checkpoint and a saved scene. The resume destination and deferred scene are independent. User settings have their own storage. See [save ownership](../SaveSystem/Architecture.md), [migration and transactions](../SaveSystem/Storage.md) and [player save rules](../../GameDesign/Mechanics/Progression/SaveProgress.md). Steps 2, 4, 6 and 17 supplied the foundation, settlement, rescue and checkpoints. Step 21 adds scene resume. Step 24 connects the main menu.

## B. Decisions during an expedition

| Step | Delivered scope | Evidence |
| --- | --- | --- |
| 7 | Rescue wave pressure and combat cues accepted. | [7D checks](../ExpeditionCombat/Acceptance.md#7d-execution-record--2026-12-01) · [Player acceptance](../ExpeditionCombat/Acceptance.md#user-acceptance--2026-12-01) |
| 8 | Torch comparison and timed refuge accepted. | [Torch tuning](../TorchAndCampfires/Torch.md) · [Live and packaged acceptance](../TorchAndCampfires/Acceptance.md) · [Further lighting checks](../../OpenItems/GS-026-TorchAndCampfires.md) |
| 9 | Mixed combat with all six rank-0 support abilities accepted. | [21 combinations](../MixedCombatSupport/Acceptance.md#comparison-sheet) · [9D results](../MixedCombatSupport/Acceptance.md#9d-execution-record--2026-12-01) · [Player acceptance](../MixedCombatSupport/Acceptance.md#player-acceptance--2026-12-01) |
| 10 | Temporary expedition upgrades accepted. | [10D saved-route, damage and reset checks](../ExpeditionUpgrades/Acceptance.md#10d-execution-record--2026-12-02) · [Player acceptance](../ExpeditionUpgrades/Acceptance.md#manual-player-acceptance) |
| 11 | Repeatable Stonebreaker Hunt after Liora rescue accepted. | [11D endings, retry and regressions](../EliteHunt/Acceptance.md#11d-execution-record--2026-12-02) · [Player acceptance](../EliteHunt/Acceptance.md#player-acceptance--2026-12-02) |
| 12 | Authoring standard and shared-gate fixture accepted. | [12D fixture and route checks](../ExpeditionRoomConnections/Acceptance.md#12d-execution-record--2026-12-02) · [Connection standard](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomConnections.md) |
| 13 | Fixed two-branch Liora rescue accepted. | [13D combat, retreat and settlement](../FixedTwoBranchRescue/Acceptance.md#13d-execution-record--2026-12-02) · [Manual check](../FixedTwoBranchRescue/Acceptance.md#manual-player-check) |
| 14 | Opt-in generated Liora rescue accepted in the first playable scope. The authored route remains the default and verified fallback. | [14D layout, fallback and replay](../ExpeditionRoomSelection/Acceptance.md#14d-execution-record) · [Player acceptance and marker feedback](../ExpeditionRoomSelection/Acceptance.md#manual-player-acceptance) · [Selection playtest](../../OpenItems/GS-036-ExpeditionRoomSelection.md) |
| 15 | Return guidance and first expedition puzzles accepted. | [15E live generated routes](../ExpeditionPuzzles/Acceptance.md#15e-execution-record) · [First-use and pacing checks](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md) |

The [combat tuning playtests](../ExpeditionCombat/CombatExperiments.md) cover the turret hitch and shotgun interval. Apply any accepted tuning at its owning system. After validating ordinary wave pressure, add a Shieldbearer, Summoner or Burrower one at a time as an authored encounter variant where the route needs that role. Teach its counterplay before using it in mixed waves. [Combat audit](../../GameDesign/CombatDesignUEDelta.md) · [Enemy roles](../../GameDesign/Mechanics/Encounters/EnemyTypes.md#дополнительные-типы)

### Step 9 heroine support in mixed combat

Keep the focused [ability regression](../MixedCombatSupport/ImplementationPlan.md) and the [three-weapon comparison](../MixedCombatSupport/Acceptance.md#comparison-sheet). Check with the base Torch and muted audio, including overlaps with enemy warnings and cleanup on return. Use an isolated rescue fixture when support must be present in the rescue arena. Step 27 owns final props and comparative frame cost. [Turret decision](../ExpeditionCombat/CombatExperiments.md#ida-turret-timing) · [GS-018](../../OpenItems/GS-018-HeroineSupportPlaytest.md)

### Expedition room assembly

Use the [accepted room connection fixture](../ExpeditionRoomConnections/Acceptance.md#12d-execution-record--2026-12-02) as the regression baseline. Steps 13 and 14 supply the accepted authored and generated routes. Compare both paths and exits on short and long layouts. Step 17 verifies that resuming restores the same layout, entry opening and shared gate state. Step 26 adds a separate interior pass after the room and encounter have been chosen.

### Step 14 semi-random assembly

Use the [implementation plan](../ExpeditionRoomSelection/ImplementationPlan.md) for all four passes and the five native mission fixtures. Preserve separate checks for the two generated Liora layouts, the authored fallback and layout reproduction.

### Step 15 expedition puzzle prototype

Use the [Step 15 plan](../ExpeditionPuzzles/ImplementationPlan.md) for guidance, fixed puzzle fixtures, selector integration and acceptance. The player confirmed both generated puzzles. The 15E Win64 scripted runs solved both with active attacks, rescued Liora and extracted. First-contact hesitation and broader play pacing remain open. [15E timings and conditions](../ExpeditionPuzzles/Acceptance.md#15e-execution-record) · [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md)

**Playtest milestone.** Measure combat, transitions, rescue and backtracking on the fixed route and on short and long generated variants. Include both branches on one outing and an early exit from active rescue. Use the [expedition timing and length targets](../../GameDesign/Mechanics/Expeditions/Expeditions.md#маршрут-и-темп) and the [puzzle timing targets](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md). Measure first attempts separately. Compare reward per minute with a run that skips the side room. After pacing, layout and step 17 resume checks, expand the catalog with Runaway Key, Three Chests, Magic Mirrors, Magic Shooting Gallery and the remaining variants. Step 28 introduces traps in a separate tested room. Track numeric encounter tuning with the room selection checks. [Room tuning](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomTuning.md) [Pacing and branches](../../OpenItems/GS-006-ExpeditionPacing.md) · [Catalog checks](../../GameDesign/Mechanics/Expeditions/ExpeditionRouteVision.md#что-проверить-до-расширения-каталога)

## C. Progress between expeditions

| Step | Delivered scope | Evidence |
| --- | --- | --- |
| 16 | Expedition XP, Maximum Health I and Pistol Damage I accepted. | [Player verdict](../HeroWeaponProgression/Acceptance.md#manual-acceptance) · [Clean campaign reference](../HeroWeaponProgression/Acceptance.md#earning-both-purchases-from-a-clean-campaign) · [Balance checks](../../OpenItems/GS-016-HeroProgressionPlaytest.md) |
| 17 | Player accepted checkpoint playtest. Cold restart verified the Start checkpoint through early extraction on fixed, generated short and long, and authored fallback Liora routes. | [17E checks and scope](../ExpeditionCheckpoints/Acceptance.md#17e-integrated-acceptance) · [Remaining cold checks](../ExpeditionCheckpoints/Acceptance.md#remaining-acceptance) · [Save playtest](../../OpenItems/GS-022-SaveProgressPlaytest.md) |
| 18 | Repeatable Resource Gathering accepted. The fixed route supports two branches, early and final extraction, and checkpoint continuation before and after the second marked cache. | [18D technical checks](../ResourceGathering/Acceptance.md#18d-execution-record) · [Player acceptance](../ResourceGathering/Acceptance.md#manual-player-acceptance) · [Implementation plan](../ResourceGathering/ImplementationPlan.md) |
| 19 | **Camp construction accepted on 2026-12-06.** The Table shows price, shortage and immediate benefit for Expedition Table II and Living Shelter I after Liora's rescue. Each purchase saves the warehouse debit and building level together before updating the card and the matching site. The player confirmed both purchase orders and persistence after restart in Win64 Development. Technical checks covered insufficient funds, repeated confirmation, both Resource Gathering payouts and the Table II prerequisite for step 20. | [Player acceptance](../CampConstruction/Acceptance.md#player-acceptance) · [Win64 verification](../CampConstruction/Acceptance.md#19d-win64-development-and-player-acceptance) · [Implementation plan](../CampConstruction/ImplementationPlan.md) · [Camp economy check](../../OpenItems/GS-007-ShelterEconomy.md) |
| 20 | **Regions and Reconnaissance accepted on 2026-12-06.** Expedition Table II opens the two-landmark route with a retreat and a final exit. Extracting with the map unlocks Borderland and its repeatable Gathering expedition. The player found the ordinary route quick and clear. Win64 checks covered map loss, retry, continuation at both landmarks and launching Borderland's Gathering after restart. | [Win64 verification and player acceptance](../RegionsAndReconnaissance/Acceptance.md#20d--win64-development-and-player-acceptance) · [Player checklist](../RegionsAndReconnaissance/ManualAcceptance.md) · [Implementation plan](../RegionsAndReconnaissance/ImplementationPlan.md) |
| 21 | **Visual novel mode accepted on 2026-12-07.** Liora's introduction opens at the Campfire after rescue. The player completed both replies, including a run from New Campaign. Win64 checks confirmed that the same choice or reaction returns after restart and that explicit completion persists. | [Player verdict](../VisualNovel/Acceptance.md#player-verdict) · [Win64 verification](../VisualNovel/Acceptance.md#21d--integrated-win64-verification-and-player-acceptance) · [Visual novel playtest](../../OpenItems/GS-021-VisualNovelPlaytest.md) |
| <a id="step-22"></a>22 | **Relationships and scene availability accepted on 2026-12-08.** The player confirmed that Liora’s new conversation worked. Technical checks covered the journal, trust, expedition qualification, postponement and both saved outcomes. | [Player verdict](../Relationships/Acceptance.md#player-verdict) · [Plan](../Relationships/ImplementationPlan.md) · [Remaining playtest checks](../../OpenItems/GS-020-RelationshipsPlaytest.md) |
| <a id="step-23"></a>23 | **Personal requests and support ranks accepted on 2026-12-08.** Liora’s copper ring can be searched for in Resource Gathering, extracted and handed over through an explicit warehouse transfer. Handover opens both paid rank tracks. Purchased ranks apply in later expeditions and count toward their difficulty budget. The first purchase and mutual romance unlock an extra scene. The player confirmed the revised feedback was clear and worked correctly. | [Player verdict](../PersonalRequests/Verification.md#player-verdict) · [Plan](../PersonalRequests/ImplementationPlan.md) · [Further support playtest](../../OpenItems/GS-018-HeroineSupportPlaytest.md) · [Further relationship playtest](../../OpenItems/GS-020-RelationshipsPlaytest.md) |

**Remaining pacing check.** On one new profile, follow Liora's rescue, repeatable Resource Gathering, the first purchase and Reconnaissance after Table II. Observe the first attempt without coaching and compare a familiar repeat. Record time, decisions, warehouse income, the next affordable purchase and recovery after an early return or defeat. Use step 18 as the reward and replay reference. [First playable loop](../../GameDesign/FirstSession.md) · [Loot comparisons](../../GameDesign/Mechanics/Progression/UpgradeLootBalance.md#как-сравнить-темп-и-доступные-покупки) · [Expedition pacing](../../OpenItems/GS-006-ExpeditionPacing.md) · [Camp economy](../../OpenItems/GS-007-ShelterEconomy.md)

Keep XP earned during an active run through resume without crediting it twice. The six scripted outings that funded both first ranks supply a pacing reference. [Clean campaign evidence](../HeroWeaponProgression/Acceptance.md#earning-both-purchases-from-a-clean-campaign) · [Checkpoint acceptance](../ExpeditionCheckpoints/Acceptance.md)

For checkpoint follow-up, steps 26, 28 and 29 extend the snapshot with the selected interior, trap and altar state respectively. [Checkpoint contract](../ExpeditionCheckpoints/ImplementationPlan.md)
