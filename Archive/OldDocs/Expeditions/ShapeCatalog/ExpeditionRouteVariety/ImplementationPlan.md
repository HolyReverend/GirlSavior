# Step 33 · Expedition route variety

> Historical step record. [Current Table generator](../../../../../Docs/GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md)

A new departure through the Expedition Table should feel different by the third room while keeping the card's familiar start, final room, objective and access rules. [Roadmap Step 33](../../../../../Docs/Technical/Roadmap/PlayableBaseline.md#step-33) · [Route design and checks, 2026-12-11](../ExpeditionRouteAssembly.md#разнообразие-новых-маршрутов)

## Starting point

The accepted Step 32 baseline has seven ordinary cards and two post-unlock weapon-location modes. Catalogs contain complete shapes. Different seeds can select the same passages, and the two weapon locations currently return to authored Gathering after unlock. Continue loads its recorded arrangement through the existing checkpoint path. The current UE 5.9 Release project uses accepted local changes on top of `c668b15`. [Launch architecture](../../../../../Docs/Technical/Architecture/CampaignAndExpeditions.md) · [Prior catalog checks](../../../../../Docs/Technical/GeneratedReconnaissance/Execution.md#other-catalog-cards)

Keep the existing core lengths, budget, room sizes, objective order, availability, threat introductions, early return, final gating and settlement. Steps 34–37 own the later changes to room sizes, room counts and workload. This step uses the existing 24 m room family and authored reusable sections.

## Delivery order

| Pass | Work | Evidence before progressing |
| --- | --- | --- |
| 33A | Compose and verify the Liora pilot from compatible sections. [Authoring](RouteAuthoring.md#liora-pilot) | Check all five agreed 11-room forms and the 12-room family. Each length reaches the early/later variation targets on both branches. |
| 33B | Apply the same authoring rules to all other Table catalogs and enable generation for both post-unlock Gathering modes. [Authoring](RouteAuthoring.md#catalog-rollout) · [Table integration](TableIntegration.md) | Reread saved catalogs and run native admission per card and length. Confirm same-card authored fallback and old run compatibility. |
| 33C | Compare consecutive generated departures and persist the preference in the initial checkpoint transaction. This can be developed alongside catalog authoring. [Selection and persistence](SelectionAndPersistence.md) | Verify ranking, bounded retries, duplicate-only admission, independent histories and unchanged history across authored, failed and resumed runs. |
| 33D | Build, cook and verify the combined change through ordinary play. [Verification](Verification.md) | Record native, rendered PIE and Win64 Development evidence and request the player verdict. |

Full acceptance includes admission and passage geometry, usable combat and retreats, actual mission settlement, persistent variety after restart and exact Continue from both entry points. Keep the step open until the player accepts the verified build.

## Required skills

- `stage-orchestrator` for dependencies, execution evidence and acceptance.
- `girlsavior-expedition-world-assembly` and `girlsavior-expedition-content-validation` for layout, live admission and saved content.
- `ue-serialization-savegames` for the campaign migration and checkpoint transaction.
- `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for targeted, rendered and cooked verification.
