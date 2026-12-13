# Pre-Table generation archive

This directory is historical. No game, editor target or active test includes these files. The scripts expect the **old** properties and can overwrite working assets if run against another checkout.

The baseline is `7b431d989c248cc2a366f7df69c8c1f04de79022`. For a historical comparison use that revision in isolation. Keep these packages outside Unreal's mounted content roots.

- [Retired content](GirlSavior/Content/) contains 19 superseded assembly catalogs and the 13B, 11-room and 12-room fixture maps at their previous relative paths.
- [Retired source](GirlSavior/Source/GirlSavior/) contains the graph validator, layout JSON codec and their generation-era test suites. The adjacent `.inl` files were once compiled into editor comparisons.
- [Authoring and probes](GirlSavior/Tests/) contains the old shell binders, generators and workload tools.
- [Originals.zip](Originals.zip) preserves the pre-cleanup copies of mixed files, including the seven catalogs with their former shape arrays, their seven receiving maps and the original combined tests. Paths are relative to the repository root.

## Catalog audit

All seven receiving maps now bind one catalog each. Each current catalog already contained every template and variant ID found in that mission’s earlier versions. Current row values and order were preserved. The last column counts complete layouts removed from the surviving asset.

| Mission | Catalogs before | Archived | Templates retained | Variants retained | Shapes removed |
| --- | ---: | ---: | ---: | ---: | ---: |
| Hunt.Stonebreaker | 4 | 3 | 10 | 45 | 32 |
| Reconnaissance.Borderland | 3 | 2 | 10 | 41 | 32 |
| Rescue.Liora | 6 | 5 | 10 | 47 | 35 |
| ResourceGathering.Borderland | 3 | 2 | 10 | 49 | 32 |
| ResourceGathering.Weapon | 4 | 3 | 10 | 51 | 32 |
| WeaponSearch.AssaultRifle | 3 | 2 | 10 | 37 | 32 |
| WeaponSearch.Shotgun | 3 | 2 | 10 | 37 | 32 |
| **Total** | **26** | **19** | **70** | **307** | **227** |

The seven assembly packages occupy 971,019 bytes on disk after consolidation. All 26 previously occupied 10,377,513 bytes. This comparison excludes maps, archive storage and cooked compression.

[Current catalog ownership](../../../Docs/Technical/Architecture/EntryPoints.md#table-catalogs) · [Cleanup checks](../../../Docs/Technical/RuntimeExpeditionGeneration/Execution.md#catalog-consolidation-13-december-2026)
