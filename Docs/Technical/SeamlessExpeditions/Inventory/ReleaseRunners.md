# Step 62 runner and cook trace

[Step 54 harness ledger](Harnesses.md) · [Runner paths](RunnerPaths.md) · [Fresh fixture recipes](Factories.md)

- [Main Menu](../../../../GirlSavior/Source/GirlSavior/Core/GirlSaviorMainMenu.cpp#L255) requests active-expedition resume through the session subsystem. Its Camp bootstrap selects SeamlessWorld by default. [Session dispatch](../../../../GirlSavior/Source/GirlSavior/Expeditions/GirlSaviorExpeditionSessionSubsystem.cpp#L1925) retains full-level travel through saved soft world references. Physical door admission and cold Continue require separate evidence.
- [Camp recovery](../../../../GirlSavior/Source/GirlSavior/Tests/CampTravelRecoveryPIE.cpp#L146) retains Editor-only travel and missing-map injections. The [Camp expedition probe](../../../../Archive/Expeditions/PreSeamless/RetiredDispatch/GirlSavior/Source/GirlSavior/Camp/GirlSaviorCampExpeditionProbe.cpp#L314) was archived after Step 62. Use the integrated roster for departures. The [room connection probe](../../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/RoomConnectionPackageProbe.cpp#L1120) opens its own Windows Development fixture map. These handlers sit outside Automation discovery. The 311-case report does not establish their current results.
- The [Reconnaissance V12](../../../../Archive/Expeditions/PreSeamless/Tests/ReconnaissanceV12PackageProbe.cpp) and [Story V13–V15](../../../../Archive/Expeditions/PreSeamless/Tests/StoryV13PackageProbe.cpp) conversion probes are outside Unreal source. A source scan found no matches for their filenames in active source, build scripts or config. The fresh factory ledger records their reset and rejection successors.
- [Default cook](../../../../GirlSavior/Config/DefaultGame.ini#L14) excludes DeveloperExpeditions and explicitly includes MainMenu, SeamlessWorld, SeamlessCamp, seven passage shells and retained authored maps. [DevelopmentCook](../../../../GirlSavior/Config/Custom/DevelopmentCook/DefaultGame.ini#L2) removes that exclusion, adds DeveloperExpeditions to AlwaysCook and originally added nine test maps. The [post-acceptance cleanup](../Refactor.md) retired SeamlessMock and the superseded dispatch probes. These declarations describe cook inputs. The cooked inventory, saved asset references and an ordinary launch are separate checks.

Run the per-case ledger with the final full-suite report and a fresh CSV path:

```powershell
python Docs/Technical/SeamlessExpeditions/Inventory/VerifyReleaseLedger.py GirlSavior/Saved/Step62Evidence/Full5/index.json GirlSavior/Saved/Step62Evidence/FinalLedger.csv
```

The CSV links the historical observations and planned disposition to each current source declaration and assertion body. The UE report supplies runtime status and warning and error counts. The source links let a reviewer compare historical labels with the current fixture. The script checks execution by leaf name, including all nine parameterized cases.

[Executed checks](../Execution62.md#candidate-and-coverage) include actual Development and Shipping cook inventories. The active campaign path in RequestResume requires a valid visit and streams the matching door after shared-world bootstrap. Generated assembly world identifiers remain necessary for catalog validation and E1 restore.
