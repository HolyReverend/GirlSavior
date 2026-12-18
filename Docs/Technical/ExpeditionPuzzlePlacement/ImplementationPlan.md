# Step 69 · Shared expedition puzzle placement

[Accepted on 2026-12-18](Execution.md). Planned on 2026-12-17 for Unreal Engine 5.9. [Further mechanics](../Roadmap/FurtherMechanics.md#step-69) follows the five trap steps. Recheck the [puzzle contract](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md#как-сборка-выбирает-головоломку), [quotas](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md#puzzle-and-trap-pacing) and [dead-end draw](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#dead-end-roll) before coding.

The player should encounter the same route rules on any mission. The [December audit](../../OpenItems/GS-036-ExpeditionRoomSelection.md#где-появляются-головоломки-и-ловушки) found optional gates only on 30–40 room Hunts and compulsory Musical Plates elsewhere. New departures must place exactly one gate at 30 or more physical rooms, zero below, and at least one optional terminal puzzle at every size. All four side families can be the sole terminal. Keep the existing mechanics, rewards, trap rules, route sizes, mission order and saved journeys.

## Delivery order

1. [Selection and admission](Selection.md). Capture the current results before edits. Implement a shared count rule, graph placement and terminal draw in the mission route generator and admission checks. Proceed when boundary fixtures pass on linear and split graphs, including deliberately invalid candidates.
2. [Catalogs and saved state](Integration.md). Wire all seven mission catalogs and both resource replay profiles. Remove the single-puzzle assumption across launch, binding and restoration. Proceed when reopened assets resolve both blockers, each sole terminal family and a combined gate and Plates plan without losing an interaction.
3. [Verification](Verification.md). Exercise normal doors, fallback and frozen saves. Accept only with no missing required rooms, bypasses, duplicate rewards or lost saves across the matrix. Record failures separately from player review. Update the [architecture](../Architecture/CampaignAndExpeditions.md), [placement audit](../../OpenItems/GS-036-ExpeditionRoomSelection.md) and [playtest](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md) with evidence.

## Required skills

Use `girlsavior-puzzle-design` for player rules, `girlsavior-expedition-content-validation` for catalog and distribution checks, `girlsavior-expedition-world-assembly` for placement and restore, `ue-run-tests` for Automation and `ue5-performance-packaging` for cooked verification.
