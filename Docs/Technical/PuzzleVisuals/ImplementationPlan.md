# Step 47 · Procedural visuals for the playable puzzles

Give each implemented expedition puzzle an identifiable silhouette and a clue the player can read at the isometric gameplay camera under the base Torch. [Roadmap](../Roadmap/PlayableBaseline.md#step-47) · [Concept sheets](../../../Arts/Visions/Abyss/Puzzles/README.md) · [Interactive object pipeline](../../Pipelines/InteractiveObjects.md)

## Scope and dependencies

The 14 December 2026 baseline is UE 5.9.0, revision `1146380`, after the accepted Abyss floor, walls, gate and chest. Four families have runtime behavior. The request to model playable content admits the vase request, musical tiers I and III, the three-choice chest room and the existing two-switch mirror room. Their actual interactions take precedence over other situations depicted on the sheets. Runaway Key, Shooting Gallery, statue laps, musical II, later chest reactions and additional mirror rules belong to [later roadmap steps](../Roadmap/FurtherMechanics.md). The separate reward uses [Step 46](../AbyssChests/Binding.md).

## Delivery order

| Pass | Output | Gate for dependent work |
| --- | --- | --- |
| 1. Inventory | Bind each [reference and silhouette](Recipes.md) to a live actor, saved identity, footprint and state. | Match both fixed puzzle fixtures and runtime table bindings against [the integration contract](Binding.md). |
| 2. Shared surface | Implement centimetre-scale mesh primitives, deterministic cosmetic keys and an opaque lit procedural material in the runtime module and Content. | Inspect normals, material channels and seed changes. Protect the clue areas and keep cosmetic sections collision-free. |
| 3. Family recipes | Build the four [prop families](Recipes.md) in Unreal. Small buffers are built on setup from the admitted run and authored or restored identity so seeded edge cuts and tooling can vary per instance. | Inspect minimum and typical geometry, recognizable silhouettes, motion pivots and a second seed. |
| 4. Gameplay binding | Install the recipes on [existing owners](Binding.md), including silent state projection. | Normal input, route availability, current chest ledger and saved states agree with the baseline. |
| 5. Integrated verification | Run [geometry, Editor and cooked checks](Verification.md). Compare actual rendered states at play distance, record evidence and ask for player acceptance. | Record results separately for each family and layout, including failures and manual observations still needed. |

## Required skills

`stage-orchestrator` tracks dependencies and verification. `girlsavior-procedural-objects` and `ue-procedural-generation` cover UE mesh creation. `girlsavior-art-direction-and-readability` and `girlsavior-visual-review` guide the reference and in-game comparison. `ue-run-tests` covers Automation evidence. See [execution](Execution.md).
