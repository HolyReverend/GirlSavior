# 27D · Packaging and acceptance

In `GirlSavior/Config/DefaultGame.ini`, add `/Game/DeveloperExpeditions` to
`DirectoriesToNeverCook`. In
`GirlSavior/Config/Custom/DevelopmentCook/DefaultGame.ini`, remove that
entry and add the same path to `DirectoriesToAlwaysCook`. Stock UE
5.9 uses the same cook settings for different executable configurations.
Use `-AdditionalCookerOptions=-CustomConfig=DevelopmentCook` on
non-Shipping cooks. Keep the default cook for Shipping. Add a Win64 packaging
entry point under `GirlSavior/Build` which picks the correct cook profile from
the requested build configuration. Keep campaign packages and map settings in
the default project configuration.

Build the Editor target first when native changes affect cooked content. Run
`./GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development`
or pass `-Configuration Shipping`. Use `-Phase Cook` and then
`-Phase Archive` with the same configuration and `-OutputRoot` when the two
actions need separate execution.

## Technical acceptance

| Environment | Action | Evidence |
| --- | --- | --- |
| Editor Automation | Run the focused Step 27 checks, then `GirlSavior`. Reopen the authored assets. | Automation JSON with zero failures and unfinished tests, and an asset comparison. |
| Rendered PIE and Win64 Development | Open the normal Table on a fresh isolated fixture and another with Liora rescued. Pick the test card. Repeat and compare room joins, encounter settings, management of the spawn and access to both exits. Complete one early and two final returns where feasible, and exercise defeat and non-terminal return. | Per-run map, identity, phase, exit and result evidence plus bank comparisons across return and restart. Include the normal campaign rescue access control and no activation flags for the card. |
| Win64 Development and Shipping | In separate output roots build, cook, stage and archive. List every `.utoc` with `UnrealPak -ListContainer=<path> -Csv=<path> -nopak`. | Actual archive inventories with both dedicated packages in Development and zero in Shipping. Confirm Camp, ordinary rescue definition and authored route in both. |
| Win64 Shipping | Start from the Main Menu and exercise the Camp Table with a clean campaign, then a forged test-checkpoint fixture and ordinary control. Attempt the dedicated map launch and reserved ID where observable. | Missing card and dedicated package, rejected test resume or launch, working ordinary card and launch. Record separately if stock Shipping ignores a map URL supplied at process startup. |

Use `GirlSavior/Saved/FixedTestExpedition/27/` for the build outputs, separate
cook, stage, archive and per-scenario users, plus evidence paths that survive
cleanup. Each scripted result needs an explicit verdict and the process exit.
Run rendered probes one at a time. Verify the archive identity by hash.

## Player acceptance

Provide a Development launcher and a short walkthrough covering two repeats,
early and final return, then an ordinary Continue. Record the player's actual
verdict in [Execution.md](Execution.md). Move the roadmap row after acceptance
and apply [the test build cleanup rule](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance).

## Required skills

- `ue-module-build-system` and `ue5-performance-packaging` for the
  installed toolchain, package configuration and archive inventory.
- `ue-testing-debugging`, `ue-run-tests` and `ue-pie-python` for
  Automation, Table travel and gameplay checks.
- `girlsavior-expedition-content-validation` for the exact saved and cooked
  packages, and `verification-before-completion` for reported evidence.
