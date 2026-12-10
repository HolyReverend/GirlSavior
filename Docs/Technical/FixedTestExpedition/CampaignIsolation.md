# 27C · Test-owned campaign lifecycle

`UGirlSaviorCampaignSaveSubsystem::InitializeFixedTestCampaign` initializes
a fresh secondary save object with the existing memory slot backend and
legacy import disabled. Construct it with the same GameInstance as its outer.
It is a private instance for the test run. The ordinary GameInstance subsystem,
its verified state, disk lease and Continue target remain independently owned.

| Boundary | Ownership and checks |
| --- | --- |
| Departure | `UGirlSaviorExpeditionSessionSubsystem::RequestLaunch` checks the source Table and then holds the test store before copying starter loadout, progression and campaign identity. Validate the candidate before dispatch. Cleanup releases an unsuccessful attempt. |
| Destination | `ValidateLaunchCampaignAccess` uses the session's run save accessor. Both checkpoint and rescue commits, rescue receipt lookup and reconciliation, and terminal settlement use that same owner. Keep campaign ID, run ID and generation checks. Verify pending writes on pause and exit through the session as well. |
| Terminal Camp return | `NotifyCampReady` transfers the verified pending test result to a Camp-world-scoped session handle before retiring the run. `GirlSaviorCampPlayerControllerResults.cpp` uses it only for showing and acknowledging the result. Regular Camp presentation uses the ordinary state. Release the handle after acknowledgement or leaving that world. |
| Leave, failure and teardown | A successful non-terminal return, replacement world and GameInstance teardown drop the test state. A failed return on the surviving expedition world keeps the same receipt and allows retry. Main Menu and later process launches use the normal save owner. |

Use one explicit storage policy check in the save subsystem. The ordinary
loader rejects a test checkpoint by ID even if its world and weapons resolve.
The ordinary checkpoint write path rejects that ID, and the isolated path
accepts it. Keep the existing bank and checkpoint formats. Test a valid
first test checkpoint, reject the same intent from the ordinary owner, and
compare the origin save before and after each exit and a cold Continue.

## Required skills

- `save-systems` and `ue-serialization-savegames` for campaign isolation and
  existing bank transactions.
- `ue-cpp-foundations` and `ue-gameplay-framework` for lifetime, world
  scoping and travel recovery.
- `test-driven-development` and `ue-testing-debugging` for rejected writes,
  successful result acknowledgement and the normal save regression checks.
