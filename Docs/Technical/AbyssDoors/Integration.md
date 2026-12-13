# Shared gate lifecycle

In `GirlSaviorRoomConnectionLayout.cpp` give the room module a hard default reference to the saved instance beside the existing closed panel. Blueprint modules inherit it. In `FGirlSaviorExpeditionLayoutMaterializer::SpawnLayoutSeamActors` finish spawning one closed combat door, keep its existing fallback and install the new presentation with the saved standard, layout seed and ConnectionId. Do not duplicate per endpoint. Keep Arch target points, wall caps, reciprocal neighbors, retreat, rescue and reward bindings intact.

Implement installation on `AGirlSaviorCombatDoor` in a dedicated source file. Reject incompatible bounds and reserve, missing material and invalid mesh. Attach a transient procedural surface at Z −150 relative to DoorBounds. Disable gameplay collision and navigation. Use a camera-only box with the door normal and route its hit to the surface through the existing foreground test. Keep rear walls solid. Register before hiding the cube, dispose partial components on failure and release only owned old parts on replacement. Retain reflected references. Reinstallation must reproduce the current state without replay.

Keep `SetOpen` authoritative for Bounds, Crosses, ClosedNavArea and the single change delegate. Project a live false-to-true edge immediately into a short eased split (initial target 0.35 s, fast initial clearance). Keep existing immediate collision changes. Repeated true does not restart. Close immediately, cancel unfinished travel, stop ticking at rest and on teardown. Checkpoint application in `GirlSaviorExpeditionRouteCheckpoint.cpp` snaps to the saved endpoint even on equal state. Verify puzzle projection and loot refresh cannot replay it. Never save animation time, create a second gameplay timer or change RNG consumption.

## Required skills

Use `girlsavior-expedition-world-assembly` for materialization and Continue, `ue-cpp-foundations` for lifetime, `ue-physics-collision` for queries and `ue-testing-debugging` for state tests.
