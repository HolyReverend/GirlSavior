---
name: ue5-metasound-dsp
description: Use when specifying, authoring, or debugging a MetaSound graph for a procedural effect, sample-based cue, loop, or parameter-driven sound in Unreal Engine.
license: MIT
---

# MetaSounds DSP

Use the sound brief to set timing and character. Choose a playable Source for an effect, a Patch for a reusable graph fragment, or a Preset when the task needs a variant of an existing graph.

1. Specify the trigger, signal path, output channels, parameter names, types, units, ranges, and defaults. Use project naming conventions. Specify one-shot completion or a loop’s stop and fade behavior.
2. For a short warning, start with a tonal or filtered noise layer multiplied by an audio-rate envelope. Route the trigger into the envelope, the shaped signal into the audio output, and the envelope’s completion into the one-shot finish output. Add another layer only if auditioning shows that the cue needs it.
3. Check individual nodes, input types, pin names, and interfaces in the installed UE 5.9 MetaSound graph editor or verified APIs. Treat schematic examples as design references. Use the project’s [Epic Unreal MCP guide](../../../Codex/UnrealMCP.md) to discover whether live graph authoring is available for the requested operation.
4. Audition the graph. If it is wired into gameplay, check trigger and finish behavior, repeat or overlap, and audibility in the actual scene. Record whether the result is a graph brief, a saved asset, or an auditioned cue.

[Signal flow examples](references/signal-flow.md) · [Epic MetaSounds documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/metasounds-in-unreal-engine)
