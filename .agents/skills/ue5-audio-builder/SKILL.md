---
name: ue5-audio-builder
description: Use when planning an Unreal audio system that joins multiple gameplay event sources, sound assets, and mix routing or lifecycle rules.
license: MIT
---

# Unreal Audio Builder

Use native Unreal audio to plan the full path from a gameplay event to the sound the player hears. Read the current architecture and reuse the project’s events, presenters, and audio assets where they already serve that purpose. [Current architecture](../../../Docs/Technical/Architecture.md)

| Part | Specify |
| --- | --- |
| Event | Gameplay owner, trigger and stop conditions, and typed parameters |
| Source | Existing or proposed Sound Wave, Sound Cue, or MetaSound, plus component ownership |
| Route | Sound Class or Submix used by the project, spatial behavior, priority, and concurrency |
| Common state | Mix or volume changes, pause behavior, and cleanup at exit or map transition |
| Acceptance | What the player should hear in isolation, under overlap, and after cleanup |

Use `gamedev-audio-designer` for perceived priorities, `ue-audio-system` for Unreal playback and mixing, `ue5-blueprint-audio` for presenter wiring, and `ue5-metasound-dsp` for individual graphs when their scope matches. Discover supported editor operations in the project’s [Epic Unreal MCP guide](../../../Codex/UnrealMCP.md).

For a combat and ambience plan, trace one enemy warning from the encounter event through the presenter and source to its mix route. Add ambient lifetime and the expected result when the warning overlaps ambience. If implementation is requested, check the isolated sound and an overlapping encounter in PIE or Standalone, then verify that looping sounds stop or transfer as specified. For planning, mark proposed assets and list the checks without claiming they ran.
