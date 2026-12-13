# Step 29 · Regional catalogs and shells

> **Historical authoring reference.** The prebuilt routes and their comparison tools were retired on 13 December 2026. Use the [current catalogs](../Architecture/EntryPoints.md#table-catalogs) and [Table verification](../RuntimeExpeditionGeneration/Verification.md) for new work. Archived scripts expect the former asset schema.

[Delivery plan](ImplementationPlan.md) · [Runtime contract](RuntimeAndReplay.md) · [Verification matrix](Verification.md)

## Starting-region content

| Asset or key | Planned binding |
| --- | --- |
| `ResourceGathering.Weapon` | `/Game/Data/DataAssets/Expeditions/DA_Expedition_ResourceGathering`, region `Abyss.Start` |
| Assembly catalog | `/Game/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_ResourceGathering`, revision 1 and profile `ResourceGathering` |
| Generated shell | `/Game/Maps/TestMaps/ResourceGatheringGenerated` |
| Authored fallback | `/Game/Maps/TestMaps/ResourceGathering` and the existing card definition |
| Tuning and rewards | Existing `DA_ExpeditionType_ResourceGathering`, `DA_CombatWaveSettings`, `DA_CombatLoot_Weapon`, and `DA_LootCache_ResourceGatheringEarly`, `Shared` and `Final` |

Use `GirlSavior/Tests/AuthorGeneratedResourceGathering29.py` with explicit author, verify and policy-activation modes. Make a new shell with the existing Gathering payloads and shared generated-world setup. Retain the encounter and route, PlayerStart, safe-area actors, navigation, lighting, feedback presenter, exits and their markers, three loot cache actors and visible branch cues. Stage their actors away from the build area. The shell's room list is empty before materialization. Bind the new assembly catalog and shared wave settings so the encounter can apply its frozen wave tuning before materialization. Preserve the authored Gathering map, existing cache assets and accepted rescue packages. [Authored Gathering script](../../../GirlSavior/Tests/AuthorResourceGathering18B.py) · [Generated shell reference](../../../Archive/Expeditions/PreTableGeneration/GirlSavior/Tests/AuthorExpeditionAssembly14B.py)

Build lengths 9 through 12 from the existing 2,400 cm straight, corner, junction and end templates. Offer two actual geometries per supported length, changing branch direction or room centers. Longer variants add passthrough rooms while keeping the same early-hub and final-gate rules. For 9–10 use one room per branch and for 11–12 use two. Each shape reserves the shared early cache/exit and the shared marked cache immediately before the final room. Use safe quiet variants for the entry, early hub and final area. Use existing eligible ordinary wave profiles for the approach and risky branch, and leave the merge clear for retreat and the ring. Read back the live shared cache and gate from the same layout. Use the existing Gathering navigation and marker actors.

Save and reopen the assets. Validate saved shapes and type-profile compatibility across the whole length range. Set the starting definition's policy to Generated only after the shell and catalog validate. Keep its saved destination as the authored map. Add the shell to `GirlSavior/Config/DefaultGame.ini` maps to cook and check the package's references to the assembly catalog, module classes, cache definitions and selected wave profiles.

## Borderland rollout

The `ResourceGathering.Borderland` card in `Abyss.Borderland` uses `DA_ExpeditionAssembly_ResourceGatheringBorderland` and `/Game/Maps/TestMaps/ResourceGatheringBorderlandGenerated`. Its authored destination and fallback are `/Game/Maps/TestMaps/ResourceGatheringBorderland`. A delivered Reconnaissance map opens the region. The saved card keeps its existing rewards and the ring request belongs to the starting-region card. [Region contract](../RegionsAndReconnaissance/ImplementationPlan.md)

Set `GS_STEP29_REGION=Borderland` in the authoring script. Reopen the catalog and shell in a fresh Editor process with the regional card still Authored, run activation, then reopen them again with the card Generated. This sequence tests both sides of the policy switch and the exact regional fallback. The generated map is in `DefaultGame.ini` maps to cook. [Authoring script](../../../Archive/Expeditions/PreTableGeneration/GirlSavior/Tests/AuthorGeneratedResourceGathering29.py) · [Rollout evidence](Execution.md#29d-borderland-rollout)

## Required skills

- `girlsavior-expedition-world-assembly` and `level-design` for branch geometry, the retained quiet return and room placement.
- `ue-data-assets-tables`, `ue-blueprint-fundamentals` and `girlsavior-expedition-content-validation` for saved cards, modules and cook references.
- `unreal-engine-skills-for-codex:unreal-mcp` for editor asset tooling where a live editor is needed.
