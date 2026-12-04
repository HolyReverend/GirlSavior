---
name: visual-novel
description: Use when implementing or debugging GirlSavior visual novel playback in Unreal, including entering a Camp conversation, portrait staging, text reveal, history, auto-read, skip-read, scene menus, input and focus handoff, or rebuilding the visible scene on resume.
---

# GirlSavior visual novel

Read the [visual novel mechanic](../../../Docs/GameDesign/Mechanics/VisualNovel/VisualNovel.md), [sprite rules](../../../Docs/GameDesign/Mechanics/VisualNovel/VisualNovelSprites.md) and [GS-021 playtest](../../../Docs/OpenItems/GS-021-VisualNovelPlaytest.md). Use the [roadmap](../../../Docs/Technical/DevelopmentRoadmap.md) for the scope of the step being implemented. Step 21 starts with Liora's first conversation by the Campfire.

- Give the C++ scene controller ownership of the active visit, its reader modes and transitions. Let the presenter project the current line, choices, history and settled portrait frame into UMG. Check the existing Camp controller's interaction and input flow before deciding who owns entry and exit. Blueprints may compose the view and play cosmetic transitions.
- Treat text reveal, the next line, explicit choice and scene completion as separate intents. Full reveal marks a line read according to the [story save contract](../../../Docs/Technical/SaveSystem/GameplayIntegration.md#story-resume-and-menus). Test instant reveal, the read-to-unread boundary, and rapid Advance while a portrait transition finishes. History, menus and a hidden panel suspend progression as specified by the mechanic.
- Give pending text, animation and asset-load completions the identity of the current visit and line. Check that closing, interrupted entry or teardown restores the proper Camp focus, camera and gameplay input and that the closing input cannot immediately reopen the conversation.
- On resume, rebuild the settled frame from the resolved scene position and draft. Observe the same line, available choices and portrait state even if the visit was interrupted during a transition.

Run the applicable GS-021 cases in Play In Editor when the runtime is available. Use [dialogue-systems](../dialogue-systems/SKILL.md) for why a line or choice is produced, and [game-quest-narrative-architect](../game-quest-narrative-architect/SKILL.md) when completing a scene changes campaign progress. Use the existing [Unreal UI, input and test routes](../../../Codex/UnrealSkills.md#visual-novel-and-narrative) for engine details.
