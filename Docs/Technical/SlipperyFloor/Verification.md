# Acceptance

[Plan](ImplementationPlan.md) · [Shared checks](../Roadmap/FurtherMechanics.md#integration-and-acceptance-across-steps-6768)

Build GirlSaviorEditor Win64 Development. Run GirlSavior automation and inspect exported results. Check all tiers, two seeds, four approach rotations, rejected fits, variant reachability, fallback and old routes. Confirm +50% area and shared gameplay and visual bounds on all three tiers. Measure axial and diagonal release at 500 and 565 cm/s against 250 and 282.5 cm with one simulation step tolerance and a 1-second full-speed stop. Check partial speed, a full reversal within 1 second, bounded smooth lateral drift while input is held, dry return, mark and late release. Attempt dash on the patch and verify no dash, cooldown or protection starts. Test dry-launched dash crossing the patch and full or blocked endings on each surface with held and released input and uninterrupted fire.

In rendered PIE and Win64 Development walk from Camp through both galleries. Record mission, seed, level, orientation and roster. Check both bypass directions without dash, pursuit, ordered trial, wrong way, retry, return and Continue incomplete, closed and claimed. Compare bag and lid after repeated claim. Inspect the wet film, spray and rings under two light positions at base Torch play distance and close up, for the hero and Pursuers in motion. Repeat muted and with reduced decoration. Confirm warning mix, comprehension, recovery and reward pacing with a player. Keep isolated profiles, logs and images outside disposable builds. Apply [cleanup after acceptance](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance).

## Required skills

Use `ue-run-tests` for automation, `girlsavior-visual-review` for captures and `girlsavior-expedition-content-validation` for generated coverage.
