# Magic Shooting Gallery · step 54

[Roadmap](../Roadmap/PlayableBaseline.md#step-54) · [Mechanic](../../GameDesign/Mechanics/Expeditions/Puzzles/MagicShootingGallery.md#механика) · [Side puzzle rules](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md) · [Playtest](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md) · [Execution](Execution.md) · [Curtain checks](Execution.md#theatre-candidate)

Give the player a voluntary test of aim and timing with a readable choice between a moving disc and a closing shutter. The 15 December 2026 design governs all three layouts. At 0c41cfb there is no gallery role, target or clock. UE 5.9 already supplies swept hero projectiles, optional challenges, seeded puzzle materials, the Table, the manual chest and revision 4 checkpoints. Extend these owners. Leave hero tuning, existing puzzle rules, maps, global lighting, the camera settings and the HUD alone. Reuse local puzzle framing to keep the timer visible.

## Curtain revision · 15 December 2026

The player approved [the four stage concepts](Presentation.md#velvet-and-finales) and the [updated design](../../GameDesign/Mechanics/Expeditions/Puzzles/MagicShootingGallery.md#занавес-и-сигнал-старта). The playable local [Package6 baseline](Execution.md#final-candidate) has an exposed stage, a one-second countdown, instantaneous lane swaps behind a brief folding pose and no curtain finale. Make the gallery perform like a tiny theatre. Keep the existing Table rows, shot contacts, fixed lanes, retry entitlement, reward transaction and checkpoint schema.

1. [Clock and projection](Runtime.md#curtain-timeline). Test manual entry, both automatic changes, interrupted movement and a retry during closure. Verify that every live round receives its entire duration.
2. [Stage, velvet and effects](Presentation.md#velvet-and-finales). Generate moving cloth, trim and external indicators. Bind the clock and two outcomes to the projection. Check geometry, materials and silent restoration before play.
3. [Integration](Runtime.md#contact-and-lifetime). Drive the actor and camera, sound and display from the same clock. Give the player one actionable start and prove the transition cannot consume a target.
4. [Rendered acceptance](Verification.md#curtain-revision). Compare all four states with the approved art from the player mark. Verify the complete path including retries and cold Continue. Retain the candidate pending a gameplay verdict.

## Original delivery order

1. [Rules and blockout](Runtime.md#round-clock). Freeze times, lanes and scoring before building the art. Check line lengths, projected separation, both orders and window endpoints with a pure model.
2. [Admission](Runtime.md#generated-routes). Author variants, reload the catalogs and test eligibility, quotas, fallback and frozen rewards. In parallel use the stable blockout to [construct the stage](Presentation.md#recipe). Check the material chain, geometry and seed independence before mounting it.
3. [Live play](Runtime.md#contact-and-lifetime). Connect start, collision, clock, interruption, retry, solution and restore to the route. Bind [diegetic responses](Presentation.md#feedback) to the same state. Test an early and a late impact and a second attempt before running the integrated suite.
4. [Verification](Verification.md). Exercise generated Table play and cold Continue. Compare rendered frames to all three references, fix defects, repeat affected checks and record limits. Player acceptance gates roadmap movement and cleanup.

## Required skills

Use `stage-orchestrator` for ownership, `girlsavior-puzzle-design` for recovery, `girlsavior-procedural-objects` for the assembly, `girlsavior-visual-review` for comparison and `ue-run-tests` for verification. Use `ue-gameplay-cameras` for framing and `ue-material-graph-effects` for animated finishes.
