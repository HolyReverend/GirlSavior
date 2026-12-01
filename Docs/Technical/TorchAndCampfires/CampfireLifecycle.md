# 8B · Hearth interaction and lifecycle

The first saved route has one optional hearth. It uses the expedition's remappable interaction action, range and line-of-sight rules. Keep the small interaction box and the larger combat boundary as separate authored volumes. [Safe-room design](../../GameDesign/Mechanics/Expeditions/SafeRooms.md)

## Required skills

Use `ue-actor-component-architecture` for the placed actor and its lifecycle, `ue-async-threading` for game-thread timers, `ue-gameplay-framework` for route interaction and recovery, `ue-physics-collision` for its two volumes, and `ue-testing-debugging` for transition tests.

## Files and interfaces

| File in `GirlSavior/Source/GirlSavior/` | Contract |
| --- | --- |
| New `Expeditions/GirlSaviorExpeditionCampfire.h/.cpp` | `AGirlSaviorExpeditionCampfire` derives from `AGirlSaviorExpeditionInteractionPoint` and uses its `SourceId` for hearth identity. The actor owns its phase, warning and expiry timers, and weak runtime link to the encounter. It references one authored `AGirlSaviorSafeArea` as its boundary. |
| `Expeditions/GirlSaviorExpeditionInteractionPoint.h` | Append `Campfire` to `EGirlSaviorExpeditionInteractionKind` to preserve existing saved enum values. Set that kind in the native campfire constructor. |
| `Expeditions/GirlSaviorExpeditionRoute.h/.cpp` | Add one optional `Campfire` reference and validate and bind it in `BindRoute`. Use `IsPointAvailable`, `FindNearestAvailablePoint`, `GetInteractionView` and `TryInteract` for prompt, nearest-target order and activation. |
| `Encounters/GirlSaviorCombatEncounter.h/.cpp` | Route queries `GetCampRunId()` and `GetRunState()`. Add `void HandleCampfireProtectionChanged(AGirlSaviorSafeArea& Boundary, bool bActive)` for the synchronous combat side of the change. [Combat contract](CombatProtection.md) |

Expose `EGirlSaviorCampfirePhase { Unlit, Burning, Spent }`, `EGirlSaviorCampfirePhase GetCampfirePhase() const` and `double GetRemainingBurnSeconds() const`. A stable observation consists of `SourceId`, phase and remaining game seconds, with zero remaining in either non-burning state. The route exposes native `OnCampfireIgnited(FGuid RunId, FName CampfireId)` as the Step 10 handoff. Use the actual `GetCampRunId()` and the authored `SourceId`, and emit only for a successful, newly committed ignition.

## State and ordering

| Phase | Boundary and timing | Interaction |
| --- | --- | --- |
| `Unlit` | Inactive. The hearth follows ordinary combat and wave rules. | Show «Зажечь костёр» when the existing interaction rules admit the hero. |
| `Burning` | Active until the game-time timer expires. The timer continues outside and stops while the world is paused. | The prompt yields to burn feedback. Further activation is unavailable. |
| `Spent` | Inactive. The normal combat rules apply. | Show a nearby spent state. A fresh route instance starts unlit. |

- [x] Use per-instance `BurnDurationSeconds = 30` and `FadeWarningSeconds = 8` as proposed first-playtest values. Validate finite `0 < FadeWarningSeconds < BurnDurationSeconds`. Use one authoritative game-time expiry timer, one warning timer and the remaining time from the expiry timer. Keep the full combat boundary through the fade. Commit `Spent` and turn protection off together in the expiry callback. Keep timer callbacks bound to the current world and run.
- [x] Use the route's current-hero, input, active-run, reach and visibility checks at both prompt and action time. Ensure the hero overlaps the protected volume at the interaction positions. Leave an empty campfire reference valid for existing maps. For maps that declare one, validate same-world references, unique identity across route points and caches, bounds, the inactive authored boundary and retreat anchors. Surface bad authored content through existing launch validation and recovery.
- [x] In `TryInteract`, use the usual rechecked candidate. Call `bool TryIgnite(AGirlSaviorCombatEncounter& Encounter)` on the bound hearth. The hearth rechecks run and phase, commits `Burning`, starts its game-time timers, activates the boundary and synchronously applies the combat changes. Publish state presentation and then the route's ignition event with the committed run and hearth identity. Repeated input resolves at most one ignition. Ignition has no healing, item cost or effect on objective completion.
- [x] Clear timers, delegates and the campfire's protection token and boundary on terminal closeout, route recovery and teardown. In `TryFinishExpedition`, do the hearth cleanup as soon as the ending becomes `Defeated`, including a pending save during the defeat pose. Keep the run-local burn over a successful pawn rebind and reapply membership to the new pawn. A recoverable nonlethal extraction-write attempt retains the same hearth and remaining time under the existing pause. If a valid optional hearth or boundary is destroyed during play, disable the remaining half and clear its prompt and protection token. Cleanup can be called twice.
- [x] Add `GirlSavior.Expeditions.Campfire.Lifecycle` in `Tests/ExpeditionCampfireTests.cpp`. Assert one `Unlit → Burning → Spent` transition and event per run, no action when dead, occluded or out of range, unchanged health and bag, pause freeze, fade once, departure and re-entry with the same clock, immediate release on expiry and each teardown path, and a fresh unlit instance on relaunch.

## 8B execution record · 2026-12-01

The worktree started at `f327a41` with the local 8A runtime, Blueprint, test and documentation changes already present. The Editor target uses UE 5.9.0, CL 60738873. The saved routes still have an empty hearth reference. The PIE checks stage temporary actors in isolated campaign sessions.

| Check | Observed result |
| --- | --- |
| Editor build and Automation | `GirlSaviorEditor Win64 Development` built successfully. All 86 tests passed. The three Campfire cases had zero warnings. The full suite retained the same 26 warnings across seven pre-existing cases. [Build](../../../GirlSavior/Saved/TorchAndCampfires/8B/Final8B/Build.log) · [Full Automation](../../../GirlSavior/Saved/TorchAndCampfires/8B/Final8B/index.json) |
| Lifecycle | The ordinary route rejects duplicate identities, invalid burn tuning, out-of-range input, an occluded hearth and input after defeat. A successful ignition publishes the actual run and hearth IDs once. The test verifies health and bag contents, pause and exit from the volume, one fade warning, expiry, a fresh run, pawn replacement, and removal of the boundary or route. [Focused Automation](../../../GirlSavior/Saved/TorchAndCampfires/8B/FocusedFinal/index.json) |
| Protection | A live preparation and an active charge stop on ignition. An intersecting enemy shot completes as removed and releases its dangerous slot. Hero and enemy projectiles from outside stop at the ward. Rotated capsule contact and outside-to-outside attack segments are covered. Walking out releases the temporary controller token. The original pocket still protects the hero. [Protection test](../../../GirlSavior/Saved/TorchAndCampfires/8B/Final8B/index.json) |
| Egress and waves | A real Pursuer stayed at Y=7,180 cm with zero speed while the Quiet–Mixed door was closed. It walked across the opened doorway, cleared the ward and remained alive and registered. Releasing the ward left one live enemy and zero reservations. The previous group's time stayed at 0.305 s. A fresh Quiet group reserved at 10.401 s and committed at 10.611 s. [Rendered PIE result](../../../GirlSavior/Saved/TorchAndCampfires/8B/PIE/PhysicalEgress/Results.json) · [Run log](../../../GirlSavior/Saved/TorchAndCampfires/8B/PIE/PhysicalEgress/Run.log) |
| Settlement faults | Both isolated Liora runs passed after injecting the existing readback and write faults. The nonlethal exit paused for at least 0.25 wall seconds and resumed with the same 29.933 game seconds remaining. After the failed retry a new wave committed and the ordinary early exit settled. The pending defeat cleared protection and the timer before any settlement retry. The tests used a temporary hearth away from the rescue and wave paths. [Pending exit](../../../GirlSavior/Saved/TorchAndCampfires/8B/SaveFaults/RetryExitVerified/Run.log) · [Pending defeat](../../../GirlSavior/Saved/TorchAndCampfires/8B/SaveFaults/DefeatPendingVerified/Run.log) |

The first saved placement and the visible flame, boundary and warning are owned by [8C](RouteAuthoring.md). The [8D acceptance](Acceptance.md) combines the real placement with player checks and the Win64 cook.
