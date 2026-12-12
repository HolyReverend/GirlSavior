# Finite encounter batches and Continue

## Runtime

`AGirlSaviorCombatRoom::FiniteEncounterRoles` holds the roster chosen during layout generation. The original roster index identifies a member throughout the run. `AGirlSaviorCombatEncounter` tracks emitted indices by room. Timed teaching and mission profiles use their existing refill rules.

The planner records the full roster and the largest authored batch. The live scheduler counts free capacity in the hall, throughout the expedition, and for each role. Even a single available member can proceed. From the largest legal batch it picks a single approach and uses path length and stable entrance ID to break ties. Checked positions must be out of view, clear, separated, and reachable along an open route. Once a hall publishes its first batch, the next batch can follow at the next poll after the shared minimum gap if space is available. While the limit is full or all positions are blocked, the scheduler retries. Leaving the hall cancels its reservation. Returning can release any remaining members.

At commit the scheduler checks the reserved recipe indices, role caps, clearance and camera again. It publishes the members that still fit. Staging and registration of that batch are atomic. If any actor fails to spawn or register, staged actors are removed and their indices remain eligible. Successful registration records the emitted indices and timestamp before activating the enemies. A hall whose entire roster was emitted stays consumed after all those enemies die or retire.

## Checkpoint compatibility

Record 10 stores pending slots and transforms with their original recipe indices. The emitted mask remains valid even when no member survives. Restore requires the recorded layout, validates pending members against the reconstructed bank and survivors against their recipe roles, then rechecks live limits when the reservation is due. Capture is blocked during batch staging.

Record 9 stored one committed group ID per room. Restore treats each such room as fully emitted and derives pending recipe indices from the old reservation order. Earlier records keep their timed refill state. Starting Gathering and Liora keep the previous finite catalog for Continue. Their new catalogs apply the altered room assignments only on fresh departures.

## Focused checks

- Confirm release of all three through six members where capacity permits and 2 + 2 + 2 with six assigned and two available. Verify the total and per-role caps, camera change, independent role and position conflicts, departure and re-entry.
- Inject a failure after the first registration in a batch and verify rollback, reservation release, and retained timing and awards.
- Round-trip partial emitted and pending state, including dead or retired members. Reject duplicate, emitted, and invalid pending indices and forged survivors. Keep one v9 committed and pending replay and the older timed refill regression.
