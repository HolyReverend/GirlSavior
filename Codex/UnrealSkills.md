# Unreal Engine skill routing

Before starting, open the `SKILL.md` named in each row that matches the task. Use the UI and audio design sections for design and review. For direct Unreal work, use the matching implementation rows and follow the [technical implementation rules](../Docs/Technical/ImplementationRules.md).

## UI and UX design

| Use this skill | When |
| --- | --- |
| `gamedev-ux-designer` | Design or review what the player does, what they learn, and how they move between screens. Use for the Expedition Board, loadout, onboarding, menu navigation, and back or cancel behavior. |
| `gamedev-ui-designer` | Design or review what a screen looks like. Use for layout, typography, icons, spacing, visual states, and UMG handoff. |
| `gamedev-hud-engineer` | Decide what stays visible in play, what appears briefly, and what takes priority when signals compete. Use for combat warnings, vitals, the weapon bar, and loot notices. |
| `gamedev-accessibility-specialist` | Design or review accessibility when the task involves subtitles or captions, text scale, color-independent cues, remapping, hold or toggle inputs, focus barriers, or flashing effects. |

Read the mechanic's design and its playtest card when it affects the task. [Open-item index](../Docs/OpenItems/Index.md)

Use the current platform, inputs, and display targets when setting layout and acceptance criteria. [Art direction](../Arts/README.md)

For an Expedition Board flow change, use `gamedev-ux-designer`. Add `gamedev-ui-designer` if the card layout changes. For widget or input changes, use `ue-ui-umg-slate` and add `ue-input-system` when changing input actions or mapping contexts. In Play In Editor (PIE), check initial and restored focus, Esc, WASD, the running Camp world, and draft behavior against [GS-019](../Docs/OpenItems/GS-019-CampInteractionPlaytest.md).

## Audio design and authoring

| Use this skill | When |
| --- | --- |
| `gamedev-audio-designer` | Specify what a sound, music layer, or mix must communicate. Use for cue timing, variants, priorities, and how to judge the sound in play. |
| `ue5-audio-builder` | Plan an audio system that joins gameplay events, sound assets, and mix routing across multiple sounds or systems. Use for shared combat and ambience, music states, or grouped volume controls. |
| `ue5-metasound-dsp` | Specify or author the graph for a procedural sound or sample-based MetaSound. Use for signal flow, graph inputs, node selection, and one-shot or loop behavior. |
| `ue5-blueprint-audio` | Wire existing gameplay events to playback, fades, or named sound parameters in a Blueprint. Use when changing an audio presenter or inspecting its Blueprint wiring. |

For a procedural enemy warning, use `gamedev-audio-designer` when deciding what the player must hear. Use `ue5-metasound-dsp` when specifying or building the graph. For a new mix shared by combat and ambient sounds, use `ue5-audio-builder` for the integration plan and `ue-audio-system` for Unreal playback, routing, spatialization, and concurrency. Use the [combat feedback checks](../Docs/OpenItems/GS-028-EnemyAttackFeedbackPlaytest.md) when the sound affects attack readability.

Use native Unreal audio for the current project. For live Widget Blueprint or audio asset work, discover the exact operation through the [Epic Unreal MCP guide](UnrealMCP.md). Check the installed UE 5.9 API and available tools before using any method or graph node from an example. Record what was created and auditioned, and what remains a proposal.

## Unreal Engine implementation

- Use the [current architecture](../Docs/Technical/Architecture.md) when a skill asks for project context. Reuse it if already read. When `ue-project-context` refreshes project facts, update that architecture file.
- Check the installed engine headers, enabled plugins, and live editor schemas as applicable when using reference skills written for earlier engine versions.

## Quod Soler skills

| Unreal task | Skill |
| --- | --- |
| Define reflected C++ types, manage UObject references, or use UE containers and delegates | `ue-cpp-foundations` |
| Set up actor or component lifecycle, attachment, spawning, or ticking | `ue-actor-component-architecture` |
| Change modules, targets, dependencies, or plugin descriptors, or diagnose build and linker errors | `ue-module-build-system` |
| Scan or refresh the recorded engine version, modules, plugins, and other project facts | `ue-project-context` |
| Work on GameMode, GameState, controllers, possession, spawning, or match flow | `ue-gameplay-framework` |
| Bind Enhanced Input actions, mapping contexts, triggers, or modifiers | `ue-input-system` |
| Change jumping, crouching, floor checks, movement modes, or prediction in CharacterMovementComponent | `ue-character-movement` |
| Work on AnimInstance, montages, blend spaces, animation state machines, or notifies | `ue-animation-system` |
| Implement GAS abilities, effects, attributes, or cues | `ue-gameplay-abilities` |
| Build or activate Game Feature plugins and their gameplay extensions | `ue-game-features` |
| Set up RPCs, property replication, relevancy, dormancy, or Iris | `ue-networking-replication` |
| Define or load Data Assets, Data Tables, curves, or soft asset references | `ue-data-assets-tables` |
| Save or load player progress, manage slots, or version serialized data | `ue-serialization-savegames` |
| Configure collision channels, traces, sweeps, overlaps, or Chaos rigid bodies | `ue-physics-collision` |
| Load or unload maps, level instances, or World Partition Data Layers | `ue-world-level-streaming` |
| Generate content with PCG, runtime meshes, or seeded placement | `ue-procedural-generation` |
| Implement AI controllers, Behavior Trees, perception, NavMesh, EQS, or Smart Objects | `ue-ai-navigation` |
| Implement StateTree tasks, conditions, transitions, or events | `ue-state-trees` |
| Build Mass Entity processors, queries, fragments, or crowd spawning | `ue-mass-entity` |
| Implement or fix UMG, Slate, Common UI, or MVVM widgets, their data, lifecycle, and focus | `ue-ui-umg-slate` |
| Control material instances, post-processing, scene captures, or render targets from C++ | `ue-materials-rendering` |
| Spawn Niagara systems, set effect parameters, or pass data to Niagara from gameplay | `ue-niagara-effects` |
| Implement or debug native playback, attenuation, spatialization, concurrency, and mix routing | `ue-audio-system` |
| Play or bind Level Sequences, set up cinematic shots, or render them | `ue-sequencer-cinematics` |
| Extend the editor with detail panels, menus, modes, or utility widgets | `ue-editor-tools` |
| Write UE tests, add logs or debug drawing, or capture profiling data | `ue-testing-debugging` |
| Run work off the game thread, dispatch results back, or schedule timers and tickers | `ue-async-threading` |

Source for this section. [Quod Soler skill catalog](https://github.com/quodsoler/unreal-engine-skills/tree/main#available-skills)

## Other installed Unreal skills

| Unreal task | Skill |
| --- | --- |
| Expose C++ APIs to Blueprint or call Blueprint events from C++ | `ue-blueprint-cpp-interop` |
| Build gameplay cameras, spring arms, view-target blends, or camera shakes | `ue-gameplay-cameras` |
| Define or query Gameplay Tags or wire gameplay messages | `ue-gameplay-tags-messaging` |
| Work on movement modes, layered moves, or rollback with the Mover plugin | `ue-mover` |
| Design module boundaries, dependency direction, or Public/Private APIs | `ue5-architecture` |
| Reproduce a project issue, check assets or logs, or narrow a regression | `ue5-debug-validation` |
| Check PIE performance, packaging configuration, or release readiness | `ue5-performance-packaging` |
| Inspect or change the open GirlSavior editor through MCP, including editor Python | `unreal-engine-skills-for-codex:unreal-mcp` with the project-specific [Unreal MCP guide](UnrealMCP.md) and the live tool schemas. |
| Create or edit an Agent Skill registered with Unreal's MCP server | `unreal-engine-skills-for-codex:unreal-skill` |

## Project skill sources

GirlSavior's design and audio authoring skills live in `.agents/skills/`. Each copy includes its upstream MIT notice.

- The five `gamedev-*` design skills adapt [bindaksu/gamedev-skills at 1ec60d3](https://github.com/bindaksu/gamedev-skills/tree/1ec60d3ba6585021c8d16a5c6db77c8c14425d9e/skills).
- The three `ue5-*` audio authoring skills adapt the licensed source of [koshimazaki/ue-audio-skills](https://github.com/koshimazaki/ue-audio-skills#maintaining). [UE-AUDIO-MCP source at 898aca6](https://github.com/koshimazaki/UE-AUDIO-MCP/tree/898aca64be83f7aa2183c5ca863c5be52c43baed/.claude/skills)
- The installed technical skills `ue-ui-umg-slate` and `ue-audio-system` come from [Quod Soler](https://github.com/quodsoler/unreal-engine-skills/tree/main/skills).
