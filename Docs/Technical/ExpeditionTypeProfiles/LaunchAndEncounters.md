# 26B · Trusted launch, waves and Unreal authoring

## Launch and map ownership

`UGirlSaviorExpeditionCatalog` holds five hard references. Map `UGirlSaviorExpeditionDefinition::Mode` to the corresponding type for the original card before any resource replay handling. Legacy combat and fixture-only CombatClear cards have no production type. In `UGirlSaviorExpeditionSessionSubsystem::RequestLaunch`, validate and copy the matching profile after resolving verified campaign and mission access, before publishing or dispatching. Packaged availability follows the existing Camp-to-catalog reference. Reject an absent, duplicate or wrong-type row in the production catalog. Synthetic tests with incomplete transient catalogs retain their legacy test path. In the generated path, confirm the assembly catalog's existing enum matches the selected type and use its recorded snapshot in planning and replay. Keep the current fallback map, shell and translation rules.

## Encounter settings

| Source | Starting values and application |
| --- | --- |
| Type | Baseline tier I, thresholds 1/3 and 2/3, health factors 1/1.10/1.20 and damage 1/1.05/1.10. Early ordinary group target 5 / interval 6 s, late 6 / 5 s. Progress adds up to 2 population and removes up to 1.5 s, refill at target minus 2, interval floor 3 s, ordinary max groups 3/4 at difficulty 0.5. Respect global/room and approach bounds. |
| Type wave policy | Allowed recurring roles Pursuer, Shooter, Charger. Mixed recipes allowed. Use live phase asset recipe order. Minimum recurring group 1 and maximum 4, minimum gap 3 s, polling interval 0.25 s. Preserve single introductions and capacity-limited top-ups. |
| Map, stage and phase wave assets | Preserve current quiet/intro/repeat/risk/active Rescue and Pursuer-intro/Shooter-repeat Reconnaissance bindings. Existing per-phase target, threshold, recipe and interval stay in their wave assets for authored phases. Generated ordinary rooms use type pressure and stage values. The global asset continues to own role caps, reservations and spatial checks. Gathering, Weapon Search and Hunt use placed opposition in their authored maps. Their wave policy is available for future generated content. |

Use `AGirlSaviorCombatEncounter::InitializeRun` after launch claim and before `LayoutMaterializer::Begin` or authored wave validation. Keep wave profile paths stable for saved pending reservations. Apply immutable policy at recipe admission, reservation and commit. Apply the same role and recipe rule in generated candidate admission and runtime. Reuse an encounter-owned copy of shared `UGirlSaviorWaveSettings` where effective numeric policy needs to change. Validate effective group settings against room and approach capacity and report content mismatches through existing recovery. Timer scheduling, placement, role caps, intro state, checkpoints and objective rules retain their current owners.

## Authoring sequence

1. Build the Editor target with the new reflected fields. Run the project Editor Python authoring route on `DA_ExpeditionCatalog` and the five assets under `/Game/Data/DataAssets/Expeditions/TypeProfiles/DA_ExpeditionType_<suffix>`. Use the baseline initializer to seed the five values, assign each reference and save the six packages. Keep IDs stable when bumping revisions.
2. Reload the catalog in a fresh process. For each of the seven production cards and its actual map, assert the correct type and existing launch policy. Sweep the five saved profiles at zero progression and high/boundary progression. For both Liora assembly catalogs assert supported path lengths, compatible mandatory slots and existing fallback. Verify reference paths in the staged Win64 package.
3. Edit a single profile in Unreal on an isolated verification copy or controlled transient editor edit of the real loaded asset. Compare the same seed and campaign inputs at revision 1 and 2. Use a generated room pressure change for Liora and a common wave gap change on one fixed wave route. Restore the baseline asset values and verify readback.

## Required skills

- `ue-data-assets-tables`, `ue-cpp-foundations` and `ue-actor-component-architecture` for trusted launch and encounter-owned policy.
- `girlsavior-expedition-content-validation` and `unreal-engine-skills-for-codex:unreal-mcp` for saved references and editor readback.
- `ue-run-tests` and `ue-pie-python` for runtime checks.
