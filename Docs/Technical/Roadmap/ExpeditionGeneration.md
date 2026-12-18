# Enable generation for all expeditions

The [playable baseline](PlayableBaseline.md#step-36) records accepted room formation and encounter workload. This page retains the original Step 37 scope and ongoing checks. [Current runtime rollout](PlayableBaseline.md#step-42) · [Design contract](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#generation-flow)

<a id="step-33"></a>
<a id="weapon-route-playtest-follow-up"></a>

[Accepted Step 33 and its original scope](PlayableBaseline.md#step-33).

<a id="step-34"></a>

[Accepted Step 34 and its original scope](PlayableBaseline.md#step-34).

<a id="step-35"></a>

[Accepted Step 35 and its original scope](PlayableBaseline.md#step-35).

<a id="step-36"></a>

[Accepted Step 36 and its original scope](PlayableBaseline.md#step-36).

## Step 37

The player accepted Step 37 on 2026-12-12 after the batch spawning and pacing update. [Acceptance and cleanup](../ExpeditionEncounterRebalance/Execution.md#player-acceptance-and-cleanup)

Use the accepted Step 36 layouts and encounter settings as the before case. The GDD workload update (`c668b15`) calls for higher required workload on comparable full paths with ordinary fights. Preserve mission goals, authored lessons and retreat routes. Compare generated Liora first and then cover the full generated Table catalog, including repeat modes. [Room fill rules](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md#как-распределяем-типы-комнат) · [Encounter tuning](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomTuning.md)

Follow the [technical implementation plan](../ExpeditionEncounterRebalance/ImplementationPlan.md) and [execution record](../ExpeditionEncounterRebalance/Execution.md).

1. **Room content and composition.** Give a free 24 × 24 m hall a combat encounter where no eligible event, objective or separate challenge fits. Reserve compatible puzzle and trap slots within their content limits. Admit only currently verified payloads. Step 37's acceptance exercises the current combat and puzzle mix. Step 41 separately supplies and validates the first repeatable trap recipe. Resolve a complete recipe with a deterministic room-specific draw filtered by mission objective, threat lessons and active openings. Assign 3–4 enemies to a standard encounter and 5–6 to a reinforced encounter. Use room and approach capacity to limit each release. Keep authored lessons and mission encounters in their own profiles.
2. **Larger spawn approaches.** Expand four-slot approaches for reinforced hall variants. For every admitted entrance, rotation and door state, require a prepared approach with clearance and a route for each assigned role. Six distinct positions let a reinforced encounter release all six when the view and live limits allow it. Check actual enemy bounds off camera, capsule clearance, navigation, the route into the room and a clear retreat. Adapt catalog and runtime group limits and entrance validation to the selected recipe or profile. Preserve compatibility with ordinary and legacy four-slot approaches. [Room acceptance](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomDimensions.md#условия-приёмки-боевой-комнаты) · [Type profile validation](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorExpeditionTypeProfile.cpp) · [Approach materialization](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorExpeditionLayoutMaterializer.cpp)
3. **Release and resume.** Reserve the largest safe batch from one approach and revalidate the slots, roles, room capacity and shared cap before commit. Release any eligible part if conditions change. Retry the rest with the shared minimum gap. If an actor fails to spawn or register, roll back that batch. Save the selected recipe with the layout and the pending reservation and emitted member indices with combat checkpoint state. Test Continue before spawn and after commit, retreat and re-entry, and legacy saves. [Wave runtime](../../../GirlSavior/Source/GirlSavior/Encounters/GirlSaviorCombatWaves.cpp) · [Combat checkpoint](../../../GirlSavior/Source/GirlSavior/Encounters/GirlSaviorCombatCheckpoint.cpp)
4. **Workload and acceptance.** Compare the early exit prefix, each full path, optional challenges and the complete layout at the same campaign progress and mission objective before and after the change. Record the old wave's first group size and the number of enemies that appeared during the actual run. Verify that the required-content score rises on each comparable full path with ordinary fights. Measure each branch separately. Explicitly quiet branches and protected sections may keep their previous workload. Record fallbacks separately. Tune per-card workload bounds using clear time, time without visible threats, damage, retreat and rewards per minute. In rendered PIE and cooked Win64 Development test one fresh spawn of five and one of six, a temporary capacity block with surviving pursuers, and a camera turn that invalidates a prepared approach. Verify that a six-member roster with two available places releases two and completes in batches without repeating members. Verify warning readability, walkable retreat with dash unavailable, mission gates and rewards. [Workload rules](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md#вес-наполнения) · [Wave checks](../../OpenItems/GS-013-EnemyWavePressure.md) · [Test build cleanup after acceptance](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance)

## Teaching and story routes

- At step 28, list the launch policy for every current card. A card can require a named authored map for a teaching or story segment, or generate a route with its own verified authored fallback. For a card that moves from authored teaching to generated repeats, specify the committed campaign condition that proves the lesson is complete and how interrupted attempts retry. Where the GDD leaves the exact card or completion condition open, record that decision before enabling the card. Preserve the existing order of introductions and the confirmed access conditions. [Teaching routes](../../GameDesign/Mechanics/Expeditions/ExpeditionRouteVision.md#что-задано-и-что-меняется) · [First enemy encounters](../../GameDesign/Mechanics/Expeditions/ExpeditionDifficulty.md#первая-встреча-с-врагом)
- A generated teaching section reserves the required encounters in order on every valid path. Preserve the first separate enemy encounters before mixed waves, protected starts, and retreats. Fixed goals such as a designated rescue room or elite arena can remain authored within a generated route. [Steps 79–82](HeroineRescue.md) bind each rescue altar to that slot and publish Ida and Saira at the Table. [Mandatory rooms and goals](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md#как-распределяем-типы-комнат)

## Shared acceptance

- In rendered PIE and Win64 Development, launch each enabled card through the ordinary Table without test flags. Verify that the packaged game contains every required profile, map and module. Test several new runs with comparable progress. Record the seed, actual room sequence, enemy variants, objectives and fallback frequency. Use pinned seeds on isolated profiles for regressions and check typical and boundary layouts. Verify physical joins, navigation, both retreat and final routes, gates, loadout, mission progress, rewards and return to Camp. Compare results with the accepted authored controls and playtest the first teaching route without coaching. [Selection checks](../../OpenItems/GS-036-ExpeditionRoomSelection.md) · [Pacing checks](../../OpenItems/GS-006-ExpeditionPacing.md)
- Generate only for a new departure. From both Main Menu and the Table, reopen the same run with the recorded route, encounter settings, objectives, loot and checkpoints. Include saves from before the rollout and active runs with a previous profile revision. A rollback of a card's launch policy applies to future departures. Verify that an active generated run still continues and that retries after early return or defeat have fresh run identities and follow the current policy. [Save checks](../../OpenItems/GS-022-SaveProgressPlaytest.md)
- Limit assembly attempts and log the cause of rejection or fallback. Count generated routes, intentional authored launches and fallbacks separately. Use the verified fallback for the same mission and rules. When neither option is valid, return to preparation with the player's selections intact and without publishing a run or writing campaign progress. Keep the input hold until the chosen route is playable. [Admission and recovery](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/LaunchAndReplay.md)
