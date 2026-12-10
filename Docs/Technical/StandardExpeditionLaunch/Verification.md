# Step 28 verification

## Automation and content

- Rebuild `GirlSaviorEditor Win64 Development` on UE 5.9. Run `GirlSavior.Expeditions.Catalog.`, `GirlSavior.ExpeditionRoomSelection.`, `GirlSavior.Save.` and `GirlSavior.Camp.ExpeditionSession`, then the full `GirlSavior.` suite. Use the project [Automation command](../../../Codex/UnrealMCP.md#build-and-recover) with a fresh report directory and log. Assert completed tests with zero failures and unfinished cases.
- Exercise fresh authored and stamped generated policies through `RequestLaunch`, old saves, authored rollback, generated Continue, legacy baseline and puzzle catalog restore, valid fallback, missing or mismatched content, rejected dispatch, and recovery after destination failure. Preserve draft, confirmed loadout and campaign generation on rejected launch. Compare save banks for the dedicated fixed test route.
- Check the saved route and generated catalog via the existing ordered introduction, both branches, physical route and bounded seed tests. Retain seeds, ordered room samples, puzzle source IDs, catalog revision and fallback reasons.

## Rendered and packaged scenarios

| Scenario | Expected evidence |
| --- | --- |
| Clean Camp and interrupted lesson | Ordinary Table loads the authored rescue. See Pursuer, Shooter and Charger in order on a deliberate run. In a separate attempt leave before a complete lesson checkpoint, acknowledge the result and retry the authored route. |
| Eligible retry without route flags | Complete the three-wave lesson and checkpoint, then retreat. Cold start from Camp and depart through the ordinary Table. Record a fresh generated run ID, actual catalog, seed and resolved layout. |
| Generated rescue outcomes | Retreat or lose before rescue, depart again with a fresh ID, activate and complete the portal on a separate attempt, use the final exit, acknowledge once and keep Liora in Camp after restart. |
| Generated puzzle and Continue | Use a representative gate layout and side-puzzle layout. Verify the side puzzle's optional reward and the gate's legitimate progression. Cold Continue from Main Menu and continue from Camp Table with the same layout, gate, objective and loot state. |
| Shipping and rollback | Inspect the Shipping IoStore inventory for the shell, catalogs, fallback, modular assets, waves and puzzles. Launch the authored and eligible generated routes through the ordinary Shipping Table. Existing checkpoint stays resumable if the launch policy is rolled back. |

Use the [generated Table and cold checkpoint probes](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GeneratedExpeditionPIEProbe.cpp) and existing rescue probe in isolated profiles. Their controls remain in Development. Use [the Win64 packager](../../../GirlSavior/Build/PackageGirlSaviorWin64.ps1) with `-Configuration Development` and `-Configuration Shipping` using a fresh `-OutputRoot` under `GirlSavior/Saved/StandardExpeditionLaunch/28`. Archive the cook if staging needs a separate phase. Keep separate retained logs, reports, fingerprints and save fixtures.

Player acceptance covers the uncoached first lesson and followed retry from the ordinary Table. Record the player's verdict before advancing the roadmap, then apply [test build cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance).

## Required skills

- `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python`, `ue5-performance-packaging` for editor and game checks.
- `girlsavior-expedition-content-validation`, `girlsavior-onboarding`, `verification-before-completion` for the saved authoring, player route and evidence.
