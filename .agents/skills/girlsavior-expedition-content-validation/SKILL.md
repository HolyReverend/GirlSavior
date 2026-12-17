---
name: girlsavior-expedition-content-validation
description: Use when validating GirlSavior expedition catalogs, saved map bindings, wave or puzzle profiles across assets, generated layout batches, or a selected expedition package that resolves in the Editor and fails in a cooked build.
metadata:
  engine-version: "5.9"
---

# GirlSavior expedition content validation

Verify the content at the point where it is consumed. Check the saved asset, the combination the mission actually selects, and the cooked build when the failure involves packaging. Report the first failing layer and the evidence.

Start with [current architecture](../../../Docs/Technical/Architecture.md), [implementation rules](../../../Docs/Technical/ImplementationRules.md) and the owning mechanic or stage. Confirm the current entry point and the exact behavior the active build supports. Use a design scenario as an acceptance target until its entry point exists. Use [world assembly](../girlsavior-expedition-world-assembly/SKILL.md) for geometry, placement, streaming and playable connectivity. Use [Unreal MCP](../../../Codex/UnrealMCP.md) for the editor connection, tool discovery and Python. Use `ue-pie-python` for live play checks, `ue-content-audit` for size and referencer inventories, or `ue-data-assets-tables` for data schema and loading APIs.

## Trace the actual selection

1. **Identify the entry point.** Start at the Expedition Table and the mission ID. Follow the saved Camp catalog, definition and destination map through the trusted launch data to the map and room bindings. For a generated case, record the mission, seed, selected layout and resolved content IDs. Capture the full package and object path of any failing reference. Distinguish values from saved content, a transient test fixture and the live run.
2. **Check the saved assets.** Validate the exact owning assets and reread the saved references and values. Inspect the class, ID, expected markers and package path. Check which validators actually ran and report skipped or unvalidated content. The [expedition catalog validator](../../../GirlSavior/Source/GirlSavior/Expeditions/GirlSaviorExpeditionCatalog.cpp) checks its mission entries and IDs. The [catalog Automation fixtures](../../../GirlSavior/Source/GirlSavior/Tests/ExpeditionCatalogTests.cpp) include saved fixed maps and mission resolution. Inspect coverage before reusing a test for a new module catalog. Use a focused editor tool or scoped read-only Python as appropriate.
3. **Check the combination.** Test the normal resolver or admission path with a known-good fixture and the smallest bad combination. IDs are unique in their declared scope. A template-local opening ID can repeat in several placements, and the resolved endpoint uses both the room instance ID and opening ID. A single resolved opening can be used by only one link in the same layout. For wave profiles, verify the assigned room, phase and advertised roles. Valid profiles can be wired to the wrong phase. Keep runtime-critical invariants in the existing resolver or consuming path and reuse the rule for editor diagnostics when practical.
4. **Check the cooked content if relevant.** Match the exact build, mission, seed and resolved layout to the failing package. Check for cook inclusion, then inclusion in the staged artifact, then actual resolution and load using the packaged log. Check candidate package coverage for the affected mission, including its fallback. Use an isolated profile and the [live campaign entry](../../../Docs/Technical/Architecture/EntryPoints.md#camp-and-expedition-table). Prepare at the Table, cross the physical mission entrance and walk both galleries to the safe ward. Check the actual mission and seed. Reserve old direct launches for isolated regressions. Retest the failing seed and a known-good control in a fresh build after an authorized fix. Cover the route variants that exercise any changed package or fallback rule.

Use the installed engine headers or live tool schema when choosing a validator API. Reuse an existing project test when it exercises the same content and entry point. Run an Editor or Automation validation when adding or changing the owning validator. Check a fresh saved package after any authorized authoring edit. For a read-only audit, report findings directly and leave asset edits to the requested work.

## Compare generated layouts across seeds

Use [generated layout review](references/generated-layout-review.md) for distribution, replayable outliers, and perceived variety across a batch. Keep hard route and content checks per layout. Use [world assembly](../girlsavior-expedition-world-assembly/SKILL.md) to verify the built route, and [expedition pacing](../girlsavior-expedition-pacing/SKILL.md) to interpret how a playable variation changes the run.

## Match the checks to the mechanic

| Work | What to prove |
| --- | --- |
| Rescue wave profiles | The unstarted, active and completed phases resolve the intended profiles at the current room. Exercise retreat and return, advertised roster compatibility, and the recheck of a pending group when its profile changes. [Step 7 plan](../../../Docs/Technical/ExpeditionCombat/ImplementationPlan.md) · [Wave pressure](../../../Docs/OpenItems/GS-013-EnemyWavePressure.md) |
| Module or layout catalog | Each authored entry meets the region, role, tier and opening requirements. The chosen plan and fallback keep required objectives and exits reachable. Test deliberately conflicting records with the existing solver or admission path where one exists. [Room selection](../../../Docs/GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md) · [GS-035](../../../Docs/OpenItems/GS-035-ExpeditionRoomConnections.md) · [GS-036](../../../Docs/OpenItems/GS-036-ExpeditionRoomSelection.md) |
| Puzzle variant and continuation | Verify the selected layout and linked gate or chest against the placement role. When resume is in scope, compare the saved unsolved, solved with closed chest, and opened states with the bag and gate from the same checkpoint. Verify the one-time award and suppress a solve cue on restoration. [Puzzle design](../../../Docs/GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md) · [GS-037](../../../Docs/OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md) |

Keep editor validation, runtime fixtures, playability and cooked results explicit. A valid package graph establishes content integrity. The corresponding playtest still owns pacing, readability and route feel.
