# Campaign and expedition contracts

The contracts below describe the current Table departure, map travel and campaign behavior. [Seamless expedition transitions](../SeamlessExpeditions/ImplementationPlan.md) owns the planned replacement, including preparation at the Table, physical door admission, suspended runs, settlement and Continue.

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

- The trusted mission topology defaults to `Linear` for existing saved definitions. `FixedTwoBranchRescue` opts a rescue into unordered room rules. The map manifest supplies reciprocal physical joins, and the route resolves its gate by connection ID. The topology also describes the two branches of a generated rescue. The separate authored world uses the fixed manifest. [Step 13A binding](../FixedTwoBranchRescue/RouteBinding.md)

All seven procedural cards and both owned-weapon Gathering variants build a revision 4 Table plan at departure. The permanent hero level and mission type select the physical budget. Count unique placements across both legs and every dead end. Each short map has two 12 m returns and one or two additional 12 m connectors. Each of the one to four spurs has a unique host and a terminal challenge. Missing or incompatible content stops preparation at the Table. [Current checks](../RuntimeExpeditionGeneration/Execution.md#table-generation-revision)

Liora uses procedural generation on the first departure. The serialized `AuthoredTeachingThenGenerated` value retains the lesson IDs and selects the same Table fitter. Teaching credit changes the set of known threats. The mission binding supplies the authored objective, expected gates and role-specific sources. Gathering uses region caches and conditionally binds Liora's ring request. Weapon search freezes its introduction, required clear and pickup or Gathering mode. Hunt binds its marked target to the final gate. Reconnaissance keeps Table II access and orders the two survey landmarks after its refuge. [Authored policy](../StandardExpeditionLaunch/LaunchPolicy.md) · [Mission admission](../RuntimeExpeditionGeneration/RuntimeLaunch.md#new-departure)

The shared materializer binds the accepted room plan, common hearths, optional floor, puzzle actions and guardian rewards. For each eligible combat hall the planner records an ordered roster and approaches. Authored lessons and designated mission phases keep their timed encounter profiles. The destination checks live traversal, objective actors and scheduler-ready entrances before handing over control. The first verified checkpoint publishes the layout and departure history together. [World assembly and readiness](../RuntimeExpeditionGeneration/RuntimeLaunch.md#materialize-the-admitted-world) · [Route comparison](../RuntimeExpeditionGeneration/RoutePlanning.md#fit-and-resolve) · [Step 37 encounter contract](../ExpeditionEncounterRebalance/Execution.md)

Checkpoint record 11 in campaign schema 20 freezes the plan and source IDs. Profile revision 4 carries side action state and [Runaway Key progress](../RunawayKey/Runtime.md). A 30–40 room Hunt can reserve a shared blocker before the quiet approach. Its compatible tier I families get equal first-choice weight. On a medium straight [Capricious Door](../CapriciousDoor/Runtime.md) the second action in the frozen pair identifies the vase or statue. On a blocking route the separate terminal puzzle comes from [Three Chests](../ThreeChests/Runtime.md), Magic Mirrors or the Magic Shooting Gallery. The Three Chests mask preserves checked roles across all six seating orders. Only a visible, unlocked cache can be claimed. Without a legal gate fit the ordinary Musical Plates route remains available. Continue resolves stored placements and restores their state without drawing a new plan. Earlier procedural revisions retain their saved bindings. Prebuilt routes have been retired. The isolated Development puzzle fixtures still verify their own authored records. [Continue contract](../RuntimeExpeditionGeneration/CheckpointAndContinue.md) · [Catalog-era architecture](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ArchitectureBeforeRuntime.md)

In non-Shipping builds the starting-region Table lists `Test.FixedExpedition`.
The card resolves a dedicated editable definition and authored world. The
session admits the route with starter equipment and a fresh memory-backed
campaign. Checkpoints, objectives, loot and the terminal result use that
campaign through acknowledgement. Main Menu Continue reads the ordinary
campaign. The default cook excludes the dedicated packages. The non-Shipping
Win64 packaging command selects the cook profile that includes them.
[Step 27](../FixedTestExpedition/ImplementationPlan.md)

See [Table catalogs](EntryPoints.md#table-catalogs) for the active assets. A failed fit leaves the player at the Table. Continue verifies the recorded plan and its dependencies without generating another route. The old shape picker and its JSON comparison files are [archived](../../../Archive/Expeditions/PreTableGeneration/README.md).

The departure copies the selected type's ID, revision and tuning into the trusted launch. The planner uses that copy with campaign inputs. The encounter uses it for wave eligibility, group limits and timing. Continue uses the saved copy. [Type profiles](../ExpeditionTypeProfiles/ImplementationPlan.md)

Navigation reflects live gate state and the committed objective. The isolated Gate I and Musical Plates I–III checks share the active Liora catalog's puzzle variants. [Navigation](../ExpeditionPuzzles/Navigation.md) · [Puzzle runtime](../ExpeditionPuzzles/PuzzleRuntime.md)

[Magic Shooting Gallery](../MagicShootingGallery/Runtime.md) uses the tiered side reward and one start point in a terminal or transit room. Revision 4 retains the variant and solved flag. The pair, timer and hit marks exist only during play. Continue restores the same idle layout or full tally with the recorded cache state. A restored projectile has no current gallery launch time.

[Magic Mirrors](../MagicMirrors/RulesAndIntegration.md) keeps the highest eligible variant in the selected terminal or transit slot. The revision 4 puzzle row carries its tier, pose, unlock and award. A historical tier I mirror paired with Musical Plates can retain the original copied side payout. Restore checks the frozen binding before applying that payout to the loot ledger. Subsequent clicks keep it unchanged.

For [Musical Plates](../MusicalPlates/Admission.md), a new Table departure retains the highest eligible tier of the selected pocket family in both the module and payload lists before placement. Continue resolves the frozen ID. A checkpoint keeps the mistake count, hint and solve state with the cache and bag. A partial cursor always restarts at the show action. The live chest slide cannot grant loot. Restoring solved state places the chest at its final position immediately and lights all four raised slabs green. Gold progress is derived from the accepted prefix of the current attempt. The camera temporarily favours the four contacts only while demonstrating the melody.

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
