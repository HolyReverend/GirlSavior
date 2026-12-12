# Launch, entry and exact Continue

## Catalog and binding

Create a separate revision of the Liora puzzle catalog at `/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLioraSmallRooms`. Preserve the existing two catalog packages, IDs, revisions, templates and content. In `GirlSaviorGeneratedExpeditionLaunch.cpp`, register the new path for the same rescue mission and validate the stored requested core length against the selected shape when actual length differs. Resolve Continue from the recorded catalog path and exact revision. Retain the current stamp, layout codec and dependency checks. A saved layout is validated and used directly rather than passed to the selection draw. Freeze published physical shapes and slot policies for the same reason.

Point the saved Liora definition's ordinary generated policy at the new catalog after the asset passes cold readback. The shell route declares both older catalog references and the new one. `AGirlSaviorCombatEncounter` checks the trusted catalog against that shell binding before materialization. Explicit hard references in the already cooked shell keep the original and new catalogs available. Failed preflight and destination admission use the current same-mission fallback or recovery path. Preserve the authored teaching condition and the blocking-puzzle fallback for a long core draw.

## Entry policy

Add a reflected policy on assembly slots with a legacy default that saves normally. Expanded routes mark plain connectors and the original quiet approach as visits only, and the selected pre-altar connector as a normal first-entry checkpoint. Keep the applied policy with the run's route bindings, reconstructed from the admitted catalog. The marker is the existing prepared entry marker for the actual incoming opening, from either direction. No small room supplies its own enemies, waves, protected zone, traps, puzzle, loot or interactions. Live pursuit can cross its seams. [GDD checkpoint rule](../../GameDesign/Mechanics/Progression/SaveProgress.md#малые-комнаты-и-контрольные-точки)

In `GirlSaviorExpeditionRouteCheckpoint.cpp`, preserve the first visit flag and gate arrival scheduling only. Continue validates that a saved first-entry marker is eligible under the recorded layout. Keep the existing rescue-active suppression, pending save lifecycle and separate objective checkpoints. Clear runtime layout bindings as part of the existing materializer and route cleanup. Fixed maps and old generated runs use their original policy. Verify native arrival scheduling, one persisted visit-only mark at the next write, and legacy and current markers after a cold process restart.

The original generated Liora catalog has a historical signature written before the fallback objective transform began using the actor transform directly. Where the default objective transform applies to an original revision 1 replay, recompute the complete old signature from the same route data and the earlier transform construction. If it exactly matches the persisted signature, keep it for the rest of the resumed run so the next verified write belongs to the same route. A fresh run keeps the current signature. Restore still validates the recorded marker, rooms, objective, sources and gates. [Historical compatibility evidence](Execution.md#historical-checkpoint-binding)

## Required skills

- `ue-serialization-savegames` for immutable catalog identity, marker validation and lifecycle.
- `girlsavior-expedition-world-assembly` for materializer and route binding.
- `girlsavior-expedition-content-validation` for the Table-to-shell registry and cooked references.
