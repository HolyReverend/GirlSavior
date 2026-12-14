# Step 46 · Procedural Abyss chests

[Roadmap](../Roadmap/PlayableBaseline.md#step-46) · [Execution](Execution.md) · [Architecture](../Architecture.md)

Make a cache worth approaching recognizable from the isometric camera under the base Torch, and make an exhausted cache obvious on return. The 14 December 2026 request extends the first marked Gathering cache to several values, with seeded wear and ornaments in geometry and material. Use the six roles in [Upgrade Loot](../../GameDesign/Mechanics/Progression/UpgradeLoot.md#сундуки-и-награды-за-цели), checked 14 December, and the [interactive pipeline](../../Pipelines/InteractiveObjects.md). Value is communicated by the authored reward family. Random contents stay secret.

The starting point is UE 5.9 Release, one shared cache Blueprint and ten native box parts with a working hinge. Reuse the actor and replace its presentation with two generated sections. The installed ProceduralMeshComponent supports different relief and damage on individual copies without an asset per combination. Build only on a changed recipe, never during lid motion. Author and cook one shared lit material. No new plugin, Blender import, placement, lock, role distribution, puzzle clue, reward, sound, camera, UI or checkpoint format.

## Delivery order

| Pass | Output and dependency | Gate |
| --- | --- | --- |
| 46A | Inspect [roles and lifecycle](Binding.md), saved definitions, shell and fixed route. Freeze the [mesh and surface contract](Appearance.md). | Identify the real IDs, silhouettes, moving parents, data overrides and late-bound rewards before coding. |
| 46B | From A build the pure mesh generator and its tests, and independently author the [procedural surface](Appearance.md#surface). | Supply first, then all six. Check buffer contracts, shader outputs and the triangle cap before approving integration. |
| 46C | Connect [data, actor and route](Binding.md#installation) using the agreed interface, retain the fallback and reopen saved content. | Automation proves the actual Blueprint, rest and motion, silent restore, deterministic variation and repeated construction. |
| 46D | Run [rendered and packaged checks](Verification.md) on stable code, inspect captures, fix failures and repeat affected checks. | Record real coverage and remaining player checks in [GS-030](../../OpenItems/GS-030-ExpeditionInventoryPlaytest.md) and [GS-009](../../OpenItems/GS-009-ArtDirection.md). |

Acceptance requires recognizable closed and empty silhouettes, visible varied finishes within a family, stable geometry and marks through Continue, unchanged one-time claims, original reach and clearance, and the first marked cache on fixed and ordinary routes. Keep the step pending until player confirmation. Apply [cleanup after acceptance](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance).

## Required skills

- `stage-orchestrator` for delivery and evidence. Use `girlsavior-procedural-objects`, `ue-actor-component-architecture` and `ue-master-material-authoring` for assembly and authoring.
- `girlsavior-art-direction-and-readability` and `girlsavior-visual-review` for the six reads. Use `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for acceptance.
