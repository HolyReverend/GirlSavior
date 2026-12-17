# Step 64 · Betraying Floor

Hide the weak surface in ordinary masonry and reveal the danger through cracks only after the first grounded contact. The concealment revision below supersedes the original marked approach. [Roadmap](../Roadmap/PlayableBaseline.md#step-64) · [Floor design](../../GameDesign/Mechanics/Expeditions/Traps/BetrayingFloor.md) · [Admission and trial](../../GameDesign/Mechanics/Expeditions/Traps/ExpeditionTraps.md) · [GS-041](../../OpenItems/GS-041-ExpeditionTrapsPlaytest.md)

Checked 2026-12-17 at f1b5d922, UE 5.9. Step 41 already provides a single 18 m replacement floor, grounded activation, navigation exclusion, collision, one second of game time, checkpoint phases and an isolated trial state machine. The materializer supplies no trial cache or route-relative heading. Cube marks have no surface variation, impact or sound. Extend this actor in the existing seamless visit. Leave mission goals, gates, campaign epoch, other traps and room lighting unchanged.

## Delivery order

1. [Contact and layout](Gameplay.md). Lock local coordinates, test existing supports and derive the frame from fitted openings. Verify walking clearance and support traces before dressing it.
2. [Presentation](Presentation.md). Build against that fixed frame in parallel with [trial integration](Integration.md). Check two seeded builds and silent state replacement before camera review.
3. [Admission and reward](Integration.md). Bind qualified combinations and stage manual claims. Compare fresh departures, legacy rows and reconstructed state before enabling new combinations.
4. [Verification](Verification.md). Exercise the physical route, inspect actual frames, correct and repeat. Keep unqualified combinations out of the live draw. Record evidence in [Execution](Execution.md). Player acceptance requires a separate verdict.

## Required skills

Use stage-orchestrator for delivery, girlsavior-procedural-objects for production, girlsavior-expedition-world-assembly for route fitting, ue-run-tests for automation and girlsavior-visual-review for acceptance.
