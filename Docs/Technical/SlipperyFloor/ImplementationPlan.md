# Step 66 · Slippery Floor

[Roadmap](../Roadmap/PlayableBaseline.md#step-66) · [Design checked 17 December 2026](../../GameDesign/Mechanics/Expeditions/Traps/SlipperyFloor.md) · [Shared rules](../../GameDesign/Mechanics/Expeditions/Traps/ExpeditionTraps.md) · [GS-041](../../OpenItems/GS-041-ExpeditionTrapsPlaytest.md) · [Execution](Execution.md)

Let a player anticipate a stop, take a reversible dry detour or lead a pursuer past a turn. In UE 5.9 the existing [slime](../StickySlime/ImplementationPlan.md) caps speed. The new family preserves speed and changes ground response. Reuse the intact slab, directed room fit, trial sequence and single verified reward transaction. Preserve legacy routes, fixed rooms, attack movement, shooting, dash protection after a valid launch, progression, trial semantics and save epoch.

The 17 December 2026 revision follows player feedback on the [first implementation](Execution.md). Enlarge the active surface by 50% in all tiers, extend full-speed stop and reversal from 0.35 seconds to up to 1 second, add smooth lateral drift during sustained movement, restrict dash starts to suitable ground outside the patch and improve wet-film and contact feedback. Use the earlier execution and its room scenarios as the comparison baseline. The revision requires new acceptance evidence.

## Delivery order

1. Establish [walking and coordinates](Movement.md). Require a shared footprint and deterministic stop and reversal checks before evaluating feedback. Block out the three paths first.
2. Connect [rooms and persistence](Rooms.md). Verify fitted openings and rejection cases, then verify the seven existing catalogs. Check a fresh route and a recorded one, including existing trial saves.
3. Build [presentation](Presentation.md) against the frozen footprint. Verify material bindings and event timing, then inspect captures and correct defects.
4. Run [acceptance](Verification.md) on the integrated revision. Require native checks, real departures, restoration and rendered evidence. Record human acceptance separately before moving the roadmap.

## Required skills

Use `stage-orchestrator` for ownership, `ue-character-movement` for response, `girlsavior-expedition-world-assembly` for placement, `girlsavior-procedural-objects` for production, `ue-run-tests` and `girlsavior-visual-review` for verification.
