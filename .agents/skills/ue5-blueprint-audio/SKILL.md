---
name: ue5-blueprint-audio
description: Use when inspecting or wiring Unreal Blueprint gameplay events to sound playback, audio component fades, or named MetaSound parameters.
license: MIT
---

# Blueprint Audio

Use the project’s existing event owner. Keep gameplay decisions in their current C++ or Blueprint owner and route committed events to the Blueprint presenter when practical. [C++ and Blueprint responsibilities](../../../Codex/Cpp.md)

1. Identify the event, presenter, asset, and lifetime. Use non-positional playback for menu feedback and positional playback for sounds located in the world. Use an Audio Component when a cue needs parameters, persistent playback, a fade, or explicit stop.
2. For a parameter-driven sound, match the Blueprint setter to the exact graph input name and type. Define when values are set relative to playback. For recurring cues, specify the owner of the component and when it stops or gets released.
3. For editor work, use the project’s [Epic Unreal MCP guide](../../../Codex/UnrealMCP.md) to discover graph inspection, editing, or compilation tools. The installed UE 5.9 editor and APIs determine node and function availability.
4. Compile the affected Blueprint and trigger the cue in PIE for implementation tasks. Check repeated events, pause or map changes if relevant, and the difference between a canceled event and a committed event.

For a Camp confirm cue, identify the confirmed action and let the presenter play once after it succeeds. Verify that returning focus, pointer hover, and canceled selection follow their own feedback rules.

[Native playback and wiring patterns](references/blueprint-patterns.md)
