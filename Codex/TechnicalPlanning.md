# Technical planning for GirlSavior

Use the roadmap row and current design directly when they define a playable outcome and observable checks. A separate plan, companion pages and skill lists are optional. Preserve existing acceptance criteria and historical records.

## Carry the step's intent into implementation

Link the governing design and state the purpose, change and checks. When resuming, reconcile material design changes with current code, assets and [open items](../Docs/OpenItems/Index.md). For a changed behavior compare the same scenario before and after where practical. Track deferred requirements with an owner and check. Keep proposals distinct from verified results.

For cross-system work, migrations or a requested plan, start with one page. Identify affected owners, entry points, state and data flow, actual files and asset wiring, dependencies, failure and retry behavior, saved data compatibility and the test that proves each risky change. Include normal player entry and manual acceptance where relevant. Split only independently maintained contracts. Follow [implementation rules](../Docs/Technical/ImplementationRules.md) including build cleanup.

Keep each numbered step in one section. For roadmap or Blender integration work consult the [asset register](../Assets/Blender/AssetRegister.md) and [integration rule](../Docs/Technical/DevelopmentRoadmap.md#blender-asset-integration). After player acceptance move the step and evidence link to the [playable baseline](../Docs/Technical/Roadmap/PlayableBaseline.md), update next step and incoming links, and keep remaining checks on cards.
