# Room binding

[Plan](ImplementationPlan.md) · [Table catalogs](../Architecture/EntryPoints.md#table-catalogs) · [Connection geometry](../ExpeditionRoomConnections/LayoutValidation.md)

## Saved references

Inspect the seven Table catalogs, resolve their template classes and verify the shared room standard. Under `/Game/Blueprints/Expeditions/Rooms`, assign `MI_AbyssFloor` only to the existing Floor static mesh component's first slot in compatible BP_RescueRoom modules, including historical sizes for Continue. Use the Blueprint subobject subsystem, compile, save the changed Blueprints and cold-load to verify. Require a centred slab with its top at zero and the approved footprint. Keep unrelated maps and the two earlier connection test Blueprints untouched. The hard reference in the component supplies the cook dependency.

## Runtime contract

In `FGirlSaviorExpeditionLayoutMaterializer`, after module FinishSpawning, configure the visible Floor once using custom primitive data on that component. Use a small native helper in `Expeditions/Rooms`. Keep the BetrayingFloor path separate, including its hidden slab and independent collision. Reuse RotateFootprint and the shared opening geometry resolution. Take dimensions from the admitted grid and clear width from the standard. The current wall and jamb cubes occupy the outer 40 cm. Match that inset to the saved geometry and recheck when introducing step 44 walls.

| Float indices | Meaning |
| --- | --- |
| 0–2 | World half extent X, Y and half clear width in cm |
| 4–6 | Active side bit mask (+X 1, +Y 2, −X 4, −Y 8), low and high 16 bits of the layout seed |

Only active opening IDs contribute. A closed gate still has a threshold. A wall cap or a touching rectangle without a connection gets continuous trim. Each opening is centred on its side. Resolve yaw before packing. Derive world-space stone variation from position and the two exact seed halves, independent of placement order or gameplay random streams. Restore recomputes inputs from the stored layout. Use no additional save fields, ticks, material instances or external resource ownership.

Reject an unresolved active opening or missing required Floor via the materializer's existing failure and actor cleanup path. Verify material identity at authoring and in tests. A visual defect must leave movement and gate rules intact. Rebuild the graph and cold-verify the saved component references before retrying a failed cook.

## Required skills

Use `girlsavior-expedition-world-assembly` for placement and restore, `girlsavior-expedition-content-validation` for catalogs, `ue-materials-rendering` for component data and `unreal-engine-skills-for-codex:unreal-mcp` for saved Blueprint checks.
