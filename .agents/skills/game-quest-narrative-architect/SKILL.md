---
name: game-quest-narrative-architect
description: Use when designing, implementing or auditing GirlSavior story progression across scenes and gameplay systems, including heroine introductions, relationships, personal requests, expedition prerequisites, the Camp Stories journal, and repeatable or blocked completion.
---

# GirlSavior quest and narrative architecture

Open the relevant [relationship rules](../../../Docs/GameDesign/Mechanics/Heroines/HeroineRelationships.md), [personal request rules](../../../Docs/GameDesign/Mechanics/Heroines/SupportRequests.md) and [save ownership](../../../Docs/Technical/SaveSystem/Architecture.md). Check [related playtest cards](../../../Docs/OpenItems/Index.md) for the affected behavior.

- For each affected milestone, identify its owner, prerequisite facts, legal transition, player-visible next step and recovery path. Read rescued status, expedition outcomes, inventory and rank from their owning systems. Keep scene availability and the Camp Stories journal aligned with the same progression facts. Distinguish an objective achieved during a run from successful extraction, and apply whichever fact the mechanic requires.
- Define when a scene changes committed progress. Use a typed campaign operation for a lasting result that groups the relationship or request transition with any inventory debit or unlock. For one-time outcomes, handle duplicate completion, retries and restart using the campaign's existing commit and recovery conventions. Use the [story save integration](../../../Docs/Technical/SaveSystem/GameplayIntegration.md#story-resume-and-menus) for draft, resume and checkpoint behavior.
- Walk prerequisites across scenes and gameplay. Include deferral, defeat, save and reload, repeat conversations and out-of-order results where relevant. Check that required milestones remain reachable and that optional branches can be deferred without silently blocking the next required step.
- For a promised later consequence, record where the fact is committed, who reads it, and what the player notices later. Compare otherwise equivalent states with and without that fact. Flag decisions promised to the player whose effect is missing or shown too early. Keep unresolved world facts linked to their [open card](../../../Docs/OpenItems/Index.md).
- For Liora's copper ring, verify that defeat before extraction leaves her request retryable, verified extraction supplies the Camp inventory fact, and finishing the handover consumes the ring once and unlocks both purchase tracks. Check the result after duplicate completion and reloading around a failed or uncertain write. Use compact state and transition checks for the affected mechanics.

Use [dialogue-systems](../dialogue-systems/SKILL.md) when evaluating branches inside a scene. Use the existing [tag, save and test routes](../../../Codex/UnrealSkills.md#visual-novel-and-narrative) for engine details.
