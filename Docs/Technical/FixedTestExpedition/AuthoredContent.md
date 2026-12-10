# 27A · Authored map and mission

Create these assets with the Unreal Editor, using
[`AuthorReconnaissance20C.py`](../../../GirlSavior/Tests/AuthorReconnaissance20C.py)
as the template for level duplication and destination rebinding.

| Property | Source | Test asset |
| --- | --- | --- |
| World | `/Game/Maps/TestMaps/RescueLiora` | `/Game/DeveloperExpeditions/FixedTestExpedition` |
| Definition | `/Game/Data/DataAssets/Expeditions/DA_Expedition_RescueLiora` | `/Game/DeveloperExpeditions/DA_Expedition_FixedTest` |
| Mission ID on asset and placed route | `Rescue.Liora` | `Test.FixedExpedition` |
| Card name | Campaign name | `Тестовая вылазка` |

1. In `GirlSavior/Tests/AuthorFixedTestExpedition27.py`, use
   `LevelEditorSubsystem.new_level_from_template` to duplicate the world.
   Change the single placed `GirlSaviorExpeditionRoute.mission_id`, save and
   reload the map. Duplicate the definition and rebind `destination_map` to
   the reloaded world. Describe the isolated test in the card description.
   Refuse to overwrite a replacement scenario that already uses the test ID.
2. Keep the 13 room identities and joins, local source IDs, game mode, portal,
   gates, checkpoints, exit roles and wave references. Update the placed route
   ID with each replacement definition. Shared dependencies stay in their
   current packages.
3. Read back the saved definition and compare source and target by stable
   identity and actor transforms. Confirm the destination owns the encounter,
   route, manifest and interaction bindings. Check both branch approaches to
   early extraction, the blocking progression gate and the approach to final
   extraction after opening. Record the source revision and wave references.

## Required skills

- `girlsavior-expedition-world-assembly` for the joins, bindings and exits.
- `girlsavior-expedition-content-validation` for reopening the exact saved
  packages and comparing encounters.
- `ue-data-assets-tables` and `ue-blueprint-fundamentals` for the existing
  definition properties and per-world instance bindings.
- `unreal-engine-skills-for-codex:unreal-mcp` for live editor inspection if
  the connection is available. The tracked Python script also supports a
  fresh editor commandlet.
