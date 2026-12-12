# Campaign and expedition contracts

Shared ownership at the Camp, route and save boundaries. [Current project architecture](../Architecture.md)

## Camp launch and travel recovery

- When engine travel fails, the expedition session waits for the world context to settle. A surviving origin restores the active action and localized error in its Camp panel or outcome overlay. A fallback world clears the stale session. An expected loaded map has 15 seconds of engine time to acknowledge the handoff. A missing expedition receiver triggers one recovery return. A missing Camp receiver retires travel ownership and preserves the verified report. Editor data validation checks the managed map's encounter and the Camp controller. [Launch and return contracts](../WeaponExpeditions/ExpeditionArchitecture.md#launch-and-return-contracts)

The Table validates a mission and its confirmed weapon and heroine slots separately. At encounter commit the session publishes the admitted launch for the expected world and run. [Weapon loadout](../Weapons/WeaponLoadout.md) · [Camp handoff](../CampPrototype/ExpeditionHandoff.md)

The saved expedition catalog defines `Abyss.Start` and its neighbor `Abyss.Borderland`. Missions without a region use `Abyss.Start`. The Table and session share the campaign access evaluator for the source region, Table II and completed Reconnaissance. A new Table visit starts in `Abyss.Start`. The Missions page shows the current region's cards in catalog order and cycles through the regions in the visit's verified campaign. Region changes keep the weapon and support draft and focus the selected mission. The session re-resolves the mission from Camp data and checks campaign access and competing save operations during destination admission. Continue requires the original verified generation and checkpoint. A fresh launch commits against the latest compatible save generation and keeps its frozen equipment and purchased stats. [Step 20 execution record](../RegionsAndReconnaissance/Acceptance.md#20c--saved-routes-and-region-selection)

## Support slots and lifecycle

- Camp validates the roster independently of mission selection. It can send zero, one or two different rescued heroine IDs with fixed slot positions. Direct slot assignment and the Blueprint toggle preserve those positions. The toggle removes the selected heroine from her own slot or fills the first empty slot. The expedition session dispatches travel with a single `CampRunId`, commits the selected slots after successful encounter setup, and clears the active run on return. The remembered slots seed the next Table visit for the same campaign within the GameInstance. [Support selection](../HeroineSupport/SelectionAndTravel.md)

A Camp-origin route binds all selected abilities before publishing the hero. An extraction save wait preserves support state while presentation is suspended. [Runtime and teardown](../HeroineSupport/Architecture.md) · [Cue reconstruction](../HeroineSupport/VisualEffects.md)

Liora's permanent ranks belong to campaign progression. A new launch freezes the active and passive rank for its selected Liora slot. A checkpoint keeps the admitted slot positions, ability IDs and ranks with the live effect state. Continue rebuilds those values from the verified checkpoint. The campaign budget counts both purchased tracks even when Liora is unselected. [Step 23 rank contract](../PersonalRequests/SupportRanks.md)

## Route shape and downstream state

- The trusted mission topology defaults to `Linear` for existing saved definitions. `FixedTwoBranchRescue` opts a rescue into unordered room rules. The map manifest supplies reciprocal physical joins, and the route resolves its gate by connection ID. The normal Liora card uses the fixed topology in the canonical `/Game/Maps/TestMaps/RescueLiora` package. [Step 13A binding](../FixedTwoBranchRescue/RouteBinding.md)

The saved mission definition selects the policy for new Table departures. Liora uses her authored lesson until a verified checkpoint records the three served introductions in campaign schema 18. An eligible later departure uses the committed campaign budget and the metric rescue catalog. The catalog pairs each candidate's 11- or 12-slot core with a 17- or 18-room physical path. The destination admits live room geometry, paths and scheduler-ready entrances before releasing input. Continue resolves the original catalog by its saved path and revision and admits that exact layout. The generated shell keeps all three earlier Liora catalog bindings. The 100 cm standard uses separate module classes for each footprint. The short EastArc loop uses two 18 m junctions. Three short forms admit compact plate pockets. Long forms retain the 24 m blocking merge. [Metric catalog](../MediumExpeditionRooms/Connections.md) [Standard launch and teaching](../StandardExpeditionLaunch/ImplementationPlan.md) · [Small-room launch and checkpoints](../SmallExpeditionRooms/LaunchAndCheckpoints.md) · [Admission, fallback and replay](../ExpeditionRoomSelection/LaunchAndReplay.md)

In the expanded Liora layouts, plain small transitions and the original quiet approach record visits. The small threshold before the altar uses the prepared checkpoint marker for the actual incoming side. The route derives eligibility from the admitted shape as part of its run binding. [Entry policy](../SmallExpeditionRooms/LaunchAndCheckpoints.md#entry-policy)

The starting-region and Borderland Gathering cards each request a catalog and generated shell for their region. Each shell binds the existing early and shared cache rules and the final gate. The starting-region shell also binds the ring pickup at the merge when Liora's request is selected. A preflight fallback runs the selected card's verified authored map and uses its fixed checkpoint format. Generated checkpoints store the assembly and use the Gathering objective and cache identities on Continue. [Step 29 rollout and verification](../GeneratedResourceGathering/Execution.md)

Each weapon card requests its own linear generated shell before and after ownership. The encounter keeps the saved one-enemy introduction and three-enemy required clear. The clear opens the gate to the pickup room, followed by the final cache and exit. After ownership, the same route uses the resource-replay objective and hides the weapon pickup. New shapes include an ungated supply cache in a passage. The original maps remain the verified fallbacks and can still reopen their older ResourceReplay checkpoints. Continue rebuilds the recorded layout, then restores the required enemy identities, gate and carried loot. [Step 30 launch and checkpoints](../GeneratedWeaponSearches/LaunchAndCheckpoint.md) · [Step 33 Table integration](../ExpeditionRouteVariety/TableIntegration.md)

The Hunt and Liora shells reference their new catalogs through GeneratedMediumRoomAssemblyCatalog. Hunt EastRun can select Capricious Door I on the last neutral passage before QuietApproach. Its outgoing gate opens on puzzle solution. The separate final gate still depends on the marked target. The original Hunt catalog remains bound for existing checkpoints. [Step 35](../MediumExpeditionRooms/Execution.md)

Generated Hunt keeps the committed Liora prerequisite and combines ordinary wave rooms with a single placed marked target. Its layout record binds that target to the arena slot and preserves the exits, caches and forward gate. Combat restore checks the target's live or defeated state against the restored objective, which controls the gate and Hunt reward transaction. [Step 31 launch and checkpoints](../GeneratedHunt/LaunchAndCheckpoint.md)

Generated Reconnaissance keeps Table II access and the locked target region check. It rebuilds a linear survey from the recorded room order, with refuge before both landmark slots, stable landmark sources and a single final gate. The materialized route supplies the same ordered interaction and retreat marker bindings as the authored route. Generated Continue checks the survey identities and layout before restoring the live gate, carried map and encounter state. [Step 32 launch and checkpoints](../GeneratedReconnaissance/LaunchAndCheckpoint.md)

New departures draw from enabled catalog shapes and compare their linked start-to-final paths with the last admitted geometry for the same card and region. The comparison aligns the first passage, ignores optional pockets and prefers a valid change visible by the third room. Campaign schema 19 writes the preference together with the initial generated checkpoint. Old saved shapes remain resolvable by ID, and Continue uses the exact checkpoint layout. [Selection and persistence](../ExpeditionRouteVariety/SelectionAndPersistence.md)

The six non-Liora generated shells retain their RoomFormation catalogs for recorded runs. Each catalog has dormant shapes for the base roles and admitted shapes with 12 m connectors and compatible 18 m junctions and interactions. One shared connector has a first-entry checkpoint. Branch cues follow the quiet and risk paths across neutral connectors. Reconnaissance resolves landmark order from the catalog selected for the run. [Step 36](../ExpeditionRoomFormation/ImplementationPlan.md)

Fresh generated Table departures use the seven finite catalogs, including the pacing revisions for Starting Gathering and Liora. The planner records one ordered roster per eligible combat hall and the materializer binds that roster and its approaches. The encounter delivers as many members as currently fit and keeps timed profiles for authored lessons and mission phases. Checkpoint record 10 stores pending slots with their recipe indices and the emitted members of each room, including enemies that are no longer live. Record 9 still restores its planned roster and original catalog, and layout JSON remains schema 4. [Step 37 plan and evidence](../ExpeditionEncounterRebalance/Execution.md)

In non-Shipping builds the starting-region Table lists `Test.FixedExpedition`.
The card resolves a dedicated editable definition and authored world. The
session admits the route with starter equipment and a fresh memory-backed
campaign. Checkpoints, objectives, loot and the terminal result use that
campaign through acknowledgement. Main Menu Continue reads the ordinary
campaign. The default cook excludes the dedicated packages. The non-Shipping
Win64 packaging command selects the cook profile that includes them.
[Step 27](../FixedTestExpedition/ImplementationPlan.md)

The layout planner owns the seeded requested length used by planning, generated launch preflight and replay. Checkpoint restore and generated Development replay use the same recorded-layout preparation after their respective identity and fallback checks. [Codebase audit](../CodebaseAudit20261206.md)

The Camp expedition catalog references one Data Asset for each of the five expedition types. The departure copies the selected type's ID, revision and tuning into the trusted launch. The planner uses that copy with campaign inputs. The encounter uses it for wave eligibility, group limits and timing with the existing authored room and phase bindings. Checkpoint record 8 stores the copy for fixed, generated and fallback routes. Continue uses the saved copy, while records 1–7 retain their legacy behavior. A Development layout with a type snapshot uses JSON schema 3. [Type profiles](../ExpeditionTypeProfiles/ImplementationPlan.md) · [Persistence and replay](../ExpeditionTypeProfiles/CheckpointAndVerification.md)

Navigation reflects live gate state and the committed objective. Step 15 covers authored and generated guidance plus Gate I and Musical Plates I/III fixtures. [Navigation](../ExpeditionPuzzles/Navigation.md) · [Runtime](../ExpeditionPuzzles/PuzzleRuntime.md) · [Layout record compatibility](../ExpeditionPuzzles/SelectionAndAuthoring.md#15d-execution-record)

Resource Gathering has its own mission mode and fixed two-branch manifest. `DA_ExpeditionCatalog` lists `ResourceGathering.Weapon`, which points to the nine-room `/Game/Maps/TestMaps/ResourceGathering` map and weapon loot profile. Native admission checks that both branches meet before the shared cache and return to the early hub. The Camp card reads the posted awards from the mission. Navigation uses the bound cache, exit and gate state. The encounter queues the shared claim through end-of-update checkpoint arbitration. The verified checkpoint supplies progress, loot, objective XP and the open gate. The terminal receipt supplies the Camp report. [Resource Gathering route](../ResourceGathering/RouteAndPresentation.md) · [Checkpoint and terminal settlement](../ResourceGathering/Persistence.md)

The checkpoint contract reconstructs layout, entry opening, route and committed run state. Reconnaissance introduced checkpoint revision 6. Step 23 adds campaign schema v16 and checkpoint revision 7 for the frozen personal request. Earlier checkpoints load with no personal request. [Checkpoint contract](../ExpeditionCheckpoints/ImplementationPlan.md) · [Storage and campaign recovery](../SaveSystem/Storage.md)

Reconnaissance queues ordered landmark interactions at the encounter's end-of-update checkpoint boundary. The first verified write commits `1/2` and a retreat marker. The second commits `2/2`, the exact region map find, objective XP and the open final gate together. Restore requires the same landmark, gate and map identities from the admitted route. [Reconnaissance checkpoint and route contract](../RegionsAndReconnaissance/Persistence.md)

## Loot and rescue transactions

- Weapon routes admit the early exit in a reachable approach room or connector before the closed progression gate. The rescue loot component requires verified evacuation before opening a rescue-gated chest. Restoring an applied rescue marker or opened rescue-gated chest checks the durable receipt for the same run, mission, heroine and awards before adopting the snapshot. [Weapon route](../WeaponExpeditions/RouteAndReward.md) · [Rescue persistence](../HeroineRescue/PersistenceAndLoot.md)

Research the award owner by source. [Enemy awards and room caps](../ExpeditionLoot/Architecture.md) · [Cache and weapon replay](../ExpeditionLoot/RepeatRuns.md#run-and-save-contract) · [Bag projection](../ExpeditionLoot/Stage03-Bag.md) · [Feed commit and replacement behavior](../ExpeditionLoot/Stage04-LootFeed.md)

The gathering loot owner accepts the early target through the ordinary cache path. It prepares the shared target and posted award as one candidate after the early claim. The staging operation leaves the live bag and feedback untouched. The projected final cache remains gated until the shared claim and award are applied together. [Mission and rewards](../ResourceGathering/MissionAndRewards.md)

An opted-in Gathering launch spawns one copper ring at the validated branch convergence. Its pickup writes a verified checkpoint before updating the run bag or emitting loot feedback. Terminal extraction delivers the ring to Camp in the verified report write. Terminal defeat loses it and leaves the request available again. Handover removes the banked ring and completes the request in one scene write. The completion gates both independently paid rank tracks. [Step 23 request contract](../PersonalRequests/ExpeditionAndCampaign.md)

The [rescue state machine](../HeroineRescue/RouteAndState.md) owns charge and threshold arbitration. [Rescue persistence](../HeroineRescue/PersistenceAndLoot.md) owns verified evacuation, the atomic roster and receipt write, and the one-time run-bag credit.

## Terminal settlement and result UI

- Weapon Search and Combat Clear require a trusted mission and matching route. The route uses confirmed enemy deaths for its gates. The encounter arbitrates extraction after the input frame so a lethal hit can cancel it. It captures objective, ending, death cause and bag before discarding run loot. A verified unapplied exit write restores the bag and allows another attempt. An uncertain write retains the exact result request for reconciliation. [Return flow](../ExpeditionSettlement/ReturnFlow.md)
- Terminal settlement commits warehouse credits, eligible weapon ownership, the full receipt and its pending RunId together. The Camp result is rebuilt from this receipt, and the same verified report authorizes the managed return. Capture reads every bag material and find. The HUD and saved report share ordering, and missing material metadata still reaches validation by ID and quantity. [Settlement and migration](../ExpeditionSettlement/CampaignSettlement.md)
- After Liora's trust scene, the first new terminal settlement with a matching managed checkpoint and a completed main objective records the qualifying run in the same v15 campaign write. Defeat qualifies after objective completion. Closing the verified report exposes the next Camp scene. The story transaction commits friendship or romance with the scene outcome, preserving the existing rescue-based support eligibility. [Qualification](../Relationships/ExpeditionQualification.md) · [Story saves](../Relationships/ProgressionAndPersistence.md)

The expected Camp controller reads the verified pending report before enabling ordinary Table actions. Acknowledgement clears the pending RunId and restores Camp input. Esc opens the Camp pause above the report. [Camp result UI](../ExpeditionSettlement/ResultsUI.md) · [Retry and return flow](../ExpeditionSettlement/ReturnFlow.md#recover-failures)

Weapon Search and Combat Clear share the managed return. Direct combat keeps the current-map retry action. [Win64 Camp loop evidence](../CampPrototype/Acceptance.md) · [Mixed-support package evidence](../MixedCombatSupport/Acceptance.md#9d-execution-record--2026-12-01)

The encounter passes the settled ending to the route to finalize the local outcome once. The durable receipt retains the exit kind. The route outcome supplies the HUD with objective completion, weapon disposition and credited materials. [Codebase audit](../CodebaseAudit20261206.md)

Reconnaissance settlement compares the map in the original run bag with the verified survey proof. Early and final extraction with the map write the unlocked region, pending result and active checkpoint removal in one campaign generation. Defeat records the map as lost. Repeating the same settlement uses the saved receipt or its archived digest. [Map delivery and recovery](../RegionsAndReconnaissance/Persistence.md)

## Progression, hearth and upgrades

Camp construction offer rules read the campaign's rescued heroine IDs and warehouse. `DA_CampPrototype` references `DT_UpgradeMaterials` for names and icons. Construction catalog failures stay outside mission admission. The campaign writer stores the material debit, building level and request receipt in one verified v12 bank. The Table II reader uses that committed snapshot. [Construction persistence](../CampConstruction/CampaignPersistence.md)

The local Camp controller opens Buildings within the saved Table visit and keeps its mission and support draft on tab changes. Verified levels drive both the purchase view and the Table and shelter variants. World presentation only changes actors attached to the owning construction site. The same refresh runs on Camp arrival and after purchase confirmation. [Table and Camp presentation](../CampConstruction/TableAndCamp.md)

Player acceptance in Win64 Development covered both purchase orders and persistence after restart. The four scripted cold reads also preserved both save-bank hashes. [Step 19 acceptance](../CampConstruction/Acceptance.md#player-acceptance)

Freeze the starting XP, experience rules, purchased stats and copied weapon rows from the same verified campaign. Keep authored base health available for temporary effects. [Launch data](../HeroWeaponProgression/LaunchAndCombat.md) · [XP and purchase transactions](../HeroWeaponProgression/CampaignTransactions.md)

The optional hearth is run-local. The encounter queues one ignition reward per run and hearth and owns the pause for choice and the optional inspector. [Hearth lifetime](../TorchAndCampfires/CampfireLifecycle.md) · [Upgrade runtime](../ExpeditionUpgrades/Runtime.md#ignition-pause-and-confirmation) · [Saved map and widget bindings](../ExpeditionUpgrades/PresentationAndRoutes.md#saved-content-readback)
