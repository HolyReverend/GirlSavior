---
name: dialogue-systems
description: Use when authoring, implementing or debugging the GirlSavior C++ dialogue runner or its scene data, including lines, choices, conditions, local branches, commands, localization keys, broken edges, or a saved line ID that no longer resolves.
---

# GirlSavior dialogue systems

Start with the [visual novel mechanic](../../../Docs/GameDesign/Mechanics/VisualNovel/VisualNovel.md) and [story save contract](../../../Docs/Technical/SaveSystem/GameplayIntegration.md#story-resume-and-menus). Inspect the current runner and authored data before proposing a new format or dependency. Follow [project data authoring rules](../../../Codex/DataDriven.md) when choosing how Unreal represents the graph.

- Specify the entry, explicit exits, stable scene, line and choice IDs, and each transition's condition and target. Keep IDs used by saves or read tracking independent of array order, localized `FText` and translation keys. If an ID must change, account for existing saved positions, draft choices and read marks with the current save migration or recovery path.
- Have the C++ runner take a snapshot of the relevant context, advance deterministically for the same context and inputs, and return a line, available choices or an explicit outcome. Validate the selected choice against the active line and current eligible choices before advancing. Keep tentative choices in the visit draft. Resolve durable effects through the owning campaign operation at completion.
- When a graph needs commands, give each supported action a typed payload and explicit timing. On resume, distinguish reconstruction of presentation from executing a transition with gameplay effects. Use the existing [asset and C++ routes](../../../Codex/UnrealSkills.md#visual-novel-and-narrative) for implementation choices.
- Validate duplicate IDs, missing targets and localization entries, and any reachable state whose conditions leave no action or intended exit. Walk representative drafts and condition combinations. Allow an authored loop with an available exit or player wait, and bound automatic stepping so a loop without player input cannot hang. For a branch bug, record the scene, line, input choice and conditions that reproduce it. Verify resume after text or translation-key edits when saved identity is in scope.

Use [visual-novel](../visual-novel/SKILL.md) for the reading and presentation flow. Use [game-quest-narrative-architect](../game-quest-narrative-architect/SKILL.md) when the branch depends on or changes progress outside the scene.
