# Rescue route and objective state

Use this document for the native route, interaction and encounter work in [Pass 6A](ImplementationPlan.md#delivery-order). Field and API names introduced below are proposed implementation names. Use the [rescue rules](../../GameDesign/Mechanics/Expeditions/HeroineRescue.md) for player behavior and [Persistence and loot](PersistenceAndLoot.md) for the save boundary.

## Required skills

Use `ue-cpp-foundations` for types and delegates, `ue-actor-component-architecture` for actor ownership and lifetime, `ue-gameplay-framework` for the normal launch and encounter flow, `ue-data-assets-tables` for mission validation, `ue-physics-collision` for the zone and `ue-testing-debugging` for the route fixture. Add `ue-input-system` when changing how an interaction action is bound or dispatched. Use other relevant skills when needed. [Unreal skill routing](../../../Codex/UnrealSkills.md)

## Owners and dependencies

```mermaid
flowchart TD
    Camp[Camp and Expedition Table] -->|Resolve trusted mission and loadout| Session[Expedition session subsystem]
    Session -->|Claim by world and RunId| Encounter[Combat encounter]
    Input[Existing expedition interaction] --> Encounter
    Encounter -->|Bind, advance and apply verified result| Route[Expedition route]
    Route -->|Authored zone and door| Scene[Portal and room actors]
    Encounter -->|Admitted objective command| Session
    Session -->|Verified campaign operations| Save[Campaign save subsystem]
    Encounter -->|Apply verified material award| Loot[Expedition loot component]
    Route -->|Read-only objective view| HUD[Combat HUD]
    Save -->|Committed roster and terminal report| Camp
```

| Owner | Authority |
| --- | --- |
| `UGirlSaviorExpeditionDefinition` and `FGirlSaviorExpeditionSpec` | Mission mode, `MissionId`, `RescuedHeroineId`, ordered room rules, initial charge duration and objective award data. Resolve the definition before travel and copy admitted values into the launch. |
| `AGirlSaviorExpeditionRoute` | Run-local phase, charge time, zone eligibility, gates and extraction request. It binds the existing actors and exposes query methods for the encounter and presentation. |
| `AGirlSaviorCombatEncounter` | Schedules the route update, arbitrates lethal damage and exit requests, orchestrates save and loot, and owns the simulation freeze and return. |
| Portal, door and room actors | Supply geometry and present applied state. The door opens through native `SetOpen`. The existing `AGirlSaviorExpeditionInteractionPoint` supplies `RescuePortal`, reach and authored collision. |
| Session, campaign and loot | Session admits the request against the current world and launch. Campaign verifies durable writes. Loot applies the verified batch to its own bag. Keep Camp and HUD as consumers of these owners. |

## 1 · Describe and bind the correct gate

- Append `EvacuateHeroine` to `EGirlSaviorExpeditionRoomRule` in `GirlSaviorExpeditionDefinition.h` so the existing serialized enum values keep their numbers. Replace the current rescue convention where a `DefeatPlacedEnemies` room is interpreted as the rescue gate through portal position. For Rescue require exactly one `EvacuateHeroine` step with a following room, an empty weapon reward and a valid heroine ID. Keep the final `PassThrough` step. Reject the new room rule in other modes.
- Add `RescueChargeDurationSeconds` to the mission definition and copied spec. Default it to `30.0` for Rescue and consume it only in that mode. Validate a finite positive value and explain the units and effect in a Russian Data Asset property comment. Keep authored time and material amounts in mission data.
- In `BindRoute`, resolve the ordered room list from `Spec.Rooms` by `RoomId`. Follow the reciprocal link to the next room, validate that both directions resolve the same initially closed door, and bind that door to the evacuation step. Its enemy kills and removals never affect opening. An actual `DefeatPlacedEnemies` room still uses existing kill-gate validation and accounting. Keep the placed-enemy roster validation for this phase and update the asset and native reader together. Saved campaigns use stable mission IDs. Step 6 has no serialized active room-rule array.
- Require the portal point, both exits and its charge `InteractionVolume` in the same world as the encounter. Require the portal anchor and all eight transformed box corners inside the evacuation room. Require the final point beyond the gate and the early point on the approach side. Preserve existing disjoint safe area, exit, portal and cache volume checks. The approach-to-arena link must be passable on the return trip even if a separate approach gate originally required a fight. Validate actual traversal in the saved map.
- `Rescue.Liora`, `Liora`, existing room IDs and existing nonempty point IDs stay stable. Give the portal a stable `SourceId` if it lacks one. Reject duplicates among route interaction sources used for persistence or reward delivery. A missing required actor, invalid binding or lost portal/door during play goes through the encounter’s existing recovery path with the mission ID and detail in the log. Build and validate bindings before enabling interaction, combat or launch commit.

## 2 · Model progression in native code

Replace `bRescueStarted` and `bRescued` with one `EGirlSaviorRescuePhase`. Keep cumulative seconds, threshold frame and save retry deadline with the route. Use `None` on non-rescue routes. A new rescue run starts in `AwaitingActivation` with zero seconds. Use the existing `GetRescueChargeFraction()` as a clamped query for presentation and probes. Keep terminal ending in the encounter and result report.

| Phase | Entry and behavior | Next transition |
| --- | --- | --- |
| `AwaitingActivation` | The hero can approach, fight and leave. The portal can be activated only once through `TryInteract` for the admitted live, active, unprotected hero with current reach and zone membership. | `Charging` on valid interaction. |
| `Charging` | On the encounter tick, accumulate finite positive game delta while the hero center is in the zone. Outside the zone, preserve the exact charge. Repeat interactions, enemies in the zone and nonlethal damage have no effect on it. | `AwaitingCommit` at the clamped target. Record the current `GFrameCounter`. |
| `AwaitingCommit` | Show the full charge and confirmation feedback. Require a later frame, an active run and a live hero before submitting a write. A hero who steps out after reaching full charge can still complete while alive. Keep a short retry cadence using the existing 0.5 game seconds. | `Evacuated` after successful verification. Terminal resolution can adopt a write already issued. |
| `Evacuated` | The verified award and complete state are applied once for the run. The forward door opens and the final exit and goal-gated cache become eligible. | The hero still chooses a return point or can be defeated. |

Use `IsHeroInRescueZone` with the existing transformed box and hero center. Match the outline to this box. Activation additionally uses `IsPawnInReach` for capsule overlap, line of sight and the existing 200 cm maximum interaction distance. Use the existing `IA_CampInteract` binding through the player controller and encounter. Evaluate availability using the same geometric checks for the prompt and actual activation. Use `CanHeroInteract` plus an explicit gameplay pause check. Charge uses world simulation time and stops when gameplay is held. UI focus and the bag overlay follow the existing combat input contract.

## 3 · Keep one resolution order

1. Preserve the encounter’s `TG_PostUpdateWork` update and `OnHeroDied` subscription. A lethal resolved result starts terminal resolution through the existing path. The threshold-frame guard must cover lethal callbacks dispatched both before and after the encounter tick in that frame. The route provides eligibility, while the encounter issues the save command.
2. While actively playing, advance charge if eligible. Check for a mature extraction request with the existing frame, hero, run, reach and point validation. A valid terminal intent takes priority over issuing a fresh rescue write on that update. Reconcile an already-issued evacuation write in terminal resolution as described in [Persistence and loot](PersistenceAndLoot.md#terminal-resolution-and-retry). The final point remains unavailable until verified completion. Keep the current early exit available before and after evacuation.
3. When there is no terminal intent, submit eligible full-charge intent through the session. On a verified receipt, apply the reward, clear the save status and call the single `CompleteRescue` transition. A duplicate result leaves the bag, gate and cue unchanged. On a temporary save error, keep the phase and door and report through the existing interaction view. Never write or open the door from overlap events or a Blueprint timeline.
4. Only advance support and wave scheduling if the encounter is still active. For Step 7, expose the bound evacuation room and the native phase to the wave selector. `Charging` and `AwaitingCommit` make that room eligible for the active profile. Before activation and after verification the room uses its default. Outside the arena, resolve pressure from the room the hero occupies. The [Step 7 scheduler](../ExpeditionCombat/ImplementationPlan.md#7a--add-the-wave-enabled-rescue-path) owns reservations and pressure changes.

## Route fixture

Build a transient approach, arena and final room using the fixture patterns in `Tests/WeaponExpeditionTests.cpp`. Enter through the normal native binding. Exercise `TryInteract`, encounter update and damage receiver APIs. Cover invalid/missing actors, rotated or scaled bounds, a retreat across the room boundary, repeated input, pause, an enemy inside, nonlethal hits, removal of a placed enemy and death both before and after the threshold update in the same frame. Show that the final point and cache stay blocked at 100% until a verified receipt and that the exit needs its own input. Use a short Data Asset duration for the test while separately asserting the saved Liora asset's 30 seconds. [Acceptance matrix](ImplementationPlan.md#acceptance-matrix)
