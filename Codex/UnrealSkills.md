# Unreal Engine skill routing

Open the `SKILL.md` for the closest implementation task. Add a skill when the work also matches its row.

For direct Unreal work, follow the project's implementation rules and current architecture. Check the project's renderer settings, installed engine APIs, enabled plugins, and live tool schemas where relevant to the task. [Implementation rules](../Docs/Technical/ImplementationRules.md) · [Current architecture](../Docs/Technical/Architecture.md)

<a id="combat-design"></a>
<a id="expedition-puzzle-design"></a>

## Player-facing changes

When an Unreal task needs a design decision or a review of what the player experiences, start with the owning mechanic and relevant playtest card. Use the [game design skill guide](GameDesignSkills.md) for that work, then choose the Unreal skill for implementation. For example, use [combat feel](GameDesignSkills.md#combat-design) to diagnose why a shot is hard to read in a busy fight, then use the relevant camera, VFX or audio skills to build the response. For a puzzle interaction, use the [puzzle design route](GameDesignSkills.md#expedition-puzzle-design) when deciding rules or feedback. Use the existing design handoff when the requested behavior is already specified. [Open-item index](../Docs/OpenItems/Index.md)

Use [girlsavior-game-feel-and-juice](../.agents/skills/girlsavior-game-feel-and-juice/SKILL.md) to choose when and how strongly a gameplay event should respond, including pickups, puzzle interactions, and extraction. Carry the accepted event and its feedback priority into the relevant Unreal [UI](#ui-and-input), [audio](#audio-authoring), or [VFX](#visual-effects-and-materials) skill. If the task changes input, action timing, or other gameplay rules, follow the owning mechanic's design and implementation route.

| Question | Design skill and Unreal check |
| --- | --- |
| Where does pressure, waiting, exploration or recovery change across the run? | [girlsavior-expedition-pacing](../.agents/skills/girlsavior-expedition-pacing/SKILL.md). Capture a full run through the normal entry and compare the affected beats in PIE. |
| How do profile, build and route change danger and committed rewards? | [girlsavior-progression-balance](../.agents/skills/girlsavior-progression-balance/SKILL.md). Use the existing launch, reward, save and test routes. Pair reproducible cases and distinguish gross gains from committed results. |
| Can a new player discover the action and apply it later without help? | [girlsavior-onboarding](../.agents/skills/girlsavior-onboarding/SKILL.md). Use the existing editor and UI routes for wiring. Reproduce in PIE and use an uncoached first-visit playtest for comprehension. |

<a id="level-design"></a>

## Expedition room assembly

Use [girlsavior-expedition-world-assembly](../.agents/skills/girlsavior-expedition-world-assembly/SKILL.md) to place or load modules, verify room joins and readiness, and restore saved layouts. This covers steps 12–14 for room connections and route assembly and step 17 for layout restoration. Use the [gameplay and world skills](#gameplay-and-world) for API details, PCG and navigation. For room shape, branch flow or extraction paths, open the [level design route](GameDesignSkills.md#level-design).

Use the [content validation route](#content-assets) when the question is whether the saved catalog, its room or profile references, and the cooked build agree.

Use [generated layout review](../.agents/skills/girlsavior-expedition-content-validation/references/generated-layout-review.md) when comparing generation across seeds. Retain the resolved layout and admission or fallback evidence for targeted PIE, checkpoint replay, or packaged checks.

<a id="ui-and-ux-design"></a>

## UI and input

For layout, player flows, HUD priorities and accessibility decisions, use [UI, UX, HUD and accessibility](GameDesignSkills.md#ui-ux-hud-and-accessibility).

| Task | Skill |
| --- | --- |
| Polish a specified menu, HUD or overlay, including UMG motion, visual hierarchy, press feedback, and transitions that can be interrupted | [girlsavior-ui-polish](../.agents/skills/girlsavior-ui-polish/SKILL.md) |
| Implement widgets, bindings, widget lifecycle, or focus in UMG, Slate, Common UI, or MVVM | `ue-ui-umg-slate` |
| Change Enhanced Input actions, mapping contexts, triggers, or modifiers | `ue-input-system` |

Use [girlsavior-visual-review](../.agents/skills/girlsavior-visual-review/SKILL.md) when designing a new or materially revised visible UMG or HUD layout, or reviewing it in Play In Editor (PIE). Define the primary action and state cues before building. In PIE, exercise the relevant flow with supported input and representative screen sizes and data.

For the Expedition Board, check focus, Esc, movement and draft selection in PIE. Use the [worked polish example](../.agents/skills/girlsavior-ui-polish/references/expedition-board.md) when refining its presentation. [Camp interaction playtest](../Docs/OpenItems/GS-019-CampInteractionPlaytest.md)

For live diagnostics, use the [rendered PIE route](UnrealMCP.md#verify-a-rendered-pie-flow). Inspect the visible tree and focus in the assigned session, then verify the state that follows the player's input.

## Visual novel and narrative

Start with the mechanic and the relevant roadmap step. For step 21, the first playable path is Liora's Campfire introduction after rescue. Use the current project architecture to verify the installed Unreal Engine build, available APIs and enabled plugins before applying the engine skills' examples. [Visual novel mechanic](../Docs/GameDesign/Mechanics/VisualNovel/VisualNovel.md) · [Roadmap](../Docs/Technical/DevelopmentRoadmap.md) · [GS-021 playtest](../Docs/OpenItems/GS-021-VisualNovelPlaytest.md)

| Use when the task involves | Skill |
| --- | --- |
| Running a scene, staging portraits, reading controls, restoring the visible frame, or returning input and focus to Camp | [`visual-novel`](../.agents/skills/visual-novel/SKILL.md) |
| Building the C++ dialogue runner or changing lines, choices, conditions, local branches, commands, localization keys, or saved line IDs | [`dialogue-systems`](../.agents/skills/dialogue-systems/SKILL.md) |
| Unlocking scenes from campaign facts, changing heroine relationships or requests, or checking progression across Camp and expeditions for blocked paths and repeat awards | [`game-quest-narrative-architect`](../.agents/skills/game-quest-narrative-architect/SKILL.md) |
| Implementing the line panel, reply buttons, history widget, or widget focus in C++ | `ue-ui-umg-slate` |
| Modelling authored scenario definitions or loading portrait and voice assets | `ue-data-assets-tables` |
| Defining Gameplay Tags for named conditions or connecting a gameplay event to its consumer when the existing architecture calls for it | `ue-gameplay-tags-messaging` |
| Storing or migrating scene position, read marks, draft choices, or committed outcomes through the [campaign save contract](../Docs/Technical/SaveSystem/GameplayIntegration.md#story-resume-and-menus) | `ue-serialization-savegames` |
| Authoring C++ automation or adding diagnostics for dialogue paths, resume, or repeated completion | `ue-testing-debugging` |

Use the [UI and input routes](#ui-and-input) for Enhanced Input changes and [editor and testing routes](#editor-testing-and-packaging) to run tests or check the scene in PIE.

<a id="audio-design-and-authoring"></a>

## Audio authoring

Use the [audio design route](GameDesignSkills.md#audio-design) when the task needs to decide what a cue should communicate or how it should sound in play.

| Task | Skill |
| --- | --- |
| Plan shared events, assets, and mix routes across sounds or audio systems | `ue5-audio-builder` |
| Specify or author a MetaSound graph, including signal flow, inputs, and one-shot or loop behavior | `ue5-metasound-dsp` |
| Wire Blueprint events to playback, fades, or named sound parameters | `ue5-blueprint-audio` |
| Implement or debug Unreal playback, spatialization, attenuation, concurrency, or mix routing | `ue-audio-system` |

Use native Unreal audio. For a warning cue, check that the sound is audible in context and the visual warning still reads with sound muted. Record which sounds were auditioned. [Attack readability playtest](../Docs/OpenItems/GS-028-EnemyAttackFeedbackPlaytest.md)

## Visual effects and materials

Use the [visual effect design route](GameDesignSkills.md#visual-effect-design) when deciding the shape, timing or meaning of a cue.

For a procedural object's finish, animated parts or local effects, start with the [procedural object workflow](../AGENTS.md#procedural-objects-in-unreal) even when the mesh stays unchanged. Add the relevant engine skills below.

| Task | Skill |
| --- | --- |
| Author a reactive material graph for dissolve, emissive pulses, scrolling UVs, or vertex displacement | `ue-material-graph-effects` |
| Create a shared master material with reusable controls, packed masks, or shader switches | `ue-master-material-authoring` |
| Author Niagara sprites, flipbooks, mesh particles, ribbon trails, or renderer bindings | `ue-niagara-renderers-and-materials` |
| Compose timed Niagara phases for warnings, impacts, portals, or projectiles | `ue-niagara-sequenced-effects` |
| Add custom Niagara behavior such as Scratch Pad logic, attribute reads, or secondary particle events | `ue-niagara-custom-modules` |
| Sample a mesh or animated pose to detach or reassemble particles along a dissolve front | `ue-niagara-mesh-disintegration` |
| Spawn or reset Niagara systems, set parameters, or pass gameplay data | `ue-niagara-effects` |
| Drive material instances, post-process settings, scene captures or render targets from C++, or diagnose Nanite material compatibility and TSR artifacts | `ue-materials-rendering` |
| Configure light components, shadows, Lumen lighting and reflections, fog, or scene exposure | `ue-lighting-and-lumen` |

Use the mechanic's gameplay area and timing. Check effects from the expedition camera under the base Torch and during overlapping effects. Check representative instances when changing a master material. [Visual direction](../Docs/GameDesign/VisualDirection.md) · [Attack readability playtest](../Docs/OpenItems/GS-028-EnemyAttackFeedbackPlaytest.md)

### Lighting and shadows

Use `ue-lighting-and-lumen` for project lighting. For the appearance of flames, sparks or smoke, use the [visual effect design route](GameDesignSkills.md#visual-effect-design).

| Area | What to check |
| --- | --- |
| Torch | Compare intensity, falloff, color, and shadows for the base and upgraded Torch on the same route. Check passages, cover, and attack warnings at the edge of the light. |
| Campfire and small hearths | Check warm light, falloff, and shadows as a hearth fades or the Campfire is upgraded. Check the protection boundary against the mechanic. |
| Abyss rooms | Check for light leaks and exposure jumps at doorways. Use the base Torch and expedition camera to check that the room feels enclosed and routes and threats remain readable. |

[Torch and campfire playtest](../Docs/OpenItems/GS-026-TorchAndCampfires.md) · [Abyss room design](../Docs/GameDesign/Mechanics/Expeditions/AbyssRoomDesign.md)

## Gameplay visual review

Use [girlsavior-art-direction-and-readability](../.agents/skills/girlsavior-art-direction-and-readability/SKILL.md) when deciding whether style, lighting, composition, or signal visibility needs to change. Check the relevant asset or scene at gameplay scale and route the edit through the owning [lighting](#lighting-and-shadows), [materials or VFX](#visual-effects-and-materials), [meshes](#content-assets), or [UI](#ui-and-input) skill.

Use [girlsavior-visual-review](../.agents/skills/girlsavior-visual-review/SKILL.md) when reviewing a room or encounter's first playable presentation, or when changes to lighting, environment, camera, HUD, or effects can compete with routes, targets, or threat cues. Compare the same player-facing moment in PIE from the gameplay camera. In the Abyss, use the base Torch and reproduce the relevant overlap, such as a charge warning during heroine support. Use the focused [UI](#ui-and-input), [effects](#visual-effects-and-materials), or [combat feel](GameDesignSkills.md#combat-design) route for the specific change.

## Unreal Engine implementation

### Project structure and C++

| Task | Skill |
| --- | --- |
| Refresh engine, module, or plugin facts in the current architecture | `ue-project-context` |
| Design module boundaries, dependencies, or public APIs | `ue5-architecture` |
| Change modules, targets, or plugin descriptors, or resolve build and linker errors | `ue-module-build-system` |
| Define reflected types, manage UObject references, or use UE containers and delegates | `ue-cpp-foundations` |
| Author Blueprint graphs, class defaults, inherited components, Construction Scripts, or instance overrides | `ue-blueprint-fundamentals` |
| Expose C++ APIs to Blueprint or call Blueprint events from C++ | `ue-blueprint-cpp-interop` |
| Run tasks off the game thread, schedule timers, or use tickers | `ue-async-threading` |

### Gameplay and world

| Task | Skill |
| --- | --- |
| Set up actor or component lifecycle, attachment, spawning, or ticking | `ue-actor-component-architecture` |
| Change GameMode, GameState, controllers, possession, travel, or match flow | `ue-gameplay-framework` |
| Implement gameplay cameras, spring arms, view-target blends, or camera shakes | `ue-gameplay-cameras` |
| Change Character Movement modes, floor checks, jumping, crouching, or prediction | `ue-character-movement` |
| Implement Mover movement modes, layered moves, or rollback | `ue-mover` |
| Work on animation instances, montages, blend spaces, state machines, or notifies | `ue-animation-system` |
| Implement GAS abilities, effects, attributes, or cues | `ue-gameplay-abilities` |
| Define Gameplay Tags, query them, or wire gameplay messages | `ue-gameplay-tags-messaging` |
| Build or activate Game Feature plugins and their extensions | `ue-game-features` |
| Implement RPCs, replication, relevancy, dormancy, or Iris | `ue-networking-replication` |
| Define or load Data Assets, Data Tables, curves, or soft references | `ue-data-assets-tables` |
| Save or load progress, manage slots, or version saved data | `ue-serialization-savegames` |
| Configure collision, traces, sweeps, overlaps, or Chaos rigid bodies | `ue-physics-collision` |
| Stream maps, level instances, or World Partition Data Layers | `ue-world-level-streaming` |
| Author or load GirlSavior expedition room modules and bind their gameplay | `girlsavior-expedition-world-assembly` |
| Plan, create, review or refine a procedural object, its materials, motion or feedback | [girlsavior-procedural-objects](../.agents/skills/girlsavior-procedural-objects/SKILL.md) and [project routing](../AGENTS.md#procedural-objects-in-unreal). Add `ue-procedural-generation` for engine APIs. |
| Scatter existing objects with PCG or seeded placement | `ue-procedural-generation`. For room joins and route restoration see [expedition room assembly](#expedition-room-assembly). |
| Implement AI controllers, Behavior Trees, perception, NavMesh, EQS, or Smart Objects | `ue-ai-navigation` |
| Implement StateTree tasks, conditions, transitions, or events | `ue-state-trees` |
| Build Mass Entity processors, queries, fragments, or crowd spawning | `ue-mass-entity` |
| Work on Level Sequences, cinematic shots, or cinematic rendering | `ue-sequencer-cinematics` |

For subsystem scope, initialization, and teardown, use `ue-cpp-foundations`. Follow the current ownership of campaign and expedition state. [Save architecture](../Docs/Technical/SaveSystem/Architecture.md)

### Content assets

| Task | Skill |
| --- | --- |
| Validate saved expedition catalogs, room bindings or phase profiles across assets, or diagnose a selected package that fails to load in a cooked build | [girlsavior-expedition-content-validation](../.agents/skills/girlsavior-expedition-content-validation/SKILL.md) |
| Import or reimport external meshes, textures, or audio and diagnose source or importer settings | `ue-importing-content` |
| Set up or diagnose existing mesh assets and components, slots, sockets, LODs, or mesh collision geometry | `ue-meshes-static-and-skeletal` |

Follow the project layout and naming rules when placing new assets. [Project layout](ProjectLayout.md)

### Editor, testing, and packaging

| Task | Skill |
| --- | --- |
| Inspect or edit live Unreal assets, use editor Python, or run editor tools | `unreal-engine-skills-for-codex:unreal-mcp` |
| Create or edit an Agent Skill registered with Unreal MCP | `unreal-engine-skills-for-codex:unreal-skill` |
| Extend the editor with detail panels, menus, modes, or widgets | `ue-editor-tools` |
| Reproduce an issue and narrow its cause using logs or asset state | `ue5-debug-validation` |
| Write or debug tests, add logs or debug drawing, or investigate CPU, GPU and memory costs with runtime stats and Unreal Insights | `ue-testing-debugging` |
| Run existing Unreal Automation tests from the command line and verify the report and log | `ue-run-tests` |
| Script a live PIE check of the game world, visible widgets, focus, input, or captures | `ue-pie-python` |
| Audit content for large assets, redirectors, or potentially unused packages | `ue-content-audit` |
| Check PIE performance or packaging and release readiness | `ue5-performance-packaging` |

For live editor work, match the editor instance and discover the exact operation from the [project MCP guide](UnrealMCP.md#discover-tools-and-verify-the-editor). Use the [rendered PIE route](UnrealMCP.md#verify-a-rendered-pie-flow) for gameplay presentation and the [profiling route](UnrealMCP.md#profile-a-running-session) for an agent-assisted capture. For saved content, check the owning validator and follow the references into the exact packaged configuration when the task depends on cook or Shipping policy.

## Skill sources

- The three GirlSavior narrative skills use ideas from [visual-novel](https://github.com/gamedev-skills/awesome-gamedev-agent-skills/tree/main/skills/genres/visual-novel), [dialogue-systems](https://github.com/gamedev-skills/awesome-gamedev-agent-skills/tree/main/skills/disciplines/dialogue-systems) and [game-quest-narrative-architect](https://github.com/ncdlek/game-dev-agent-skills/tree/main/skills/game-quest-narrative-architect). [Shiden](https://github.com/HANON-games/Shiden) is an optional Unreal reference for line-level read tracking, [history](https://github.com/HANON-games/Shiden/wiki/Backlog-Specifications), and [extensible scenario commands](https://github.com/HANON-games/Shiden/wiki/Custom-Commands).
- `girlsavior-expedition-content-validation` uses GirlSavior's catalog and route contracts. Kevin Buckley's references informed the treatment of asset validation, editor scripting and package references. [Data validation](https://github.com/kevinpbuckley/unreal-engine-skills/blob/4cc51e6fa4a277f846ae2c5771a5ac7743e491a8/skills/core/ue-data-driven-design/references/data-assets-and-validation.md) · [Editor scripting](https://github.com/kevinpbuckley/unreal-engine-skills/tree/4cc51e6fa4a277f846ae2c5771a5ac7743e491a8/skills/core/ue-editor-scripting-and-python) · [Asset management](https://github.com/kevinpbuckley/unreal-engine-skills/tree/4cc51e6fa4a277f846ae2c5771a5ac7743e491a8/skills/core/ue-asset-management)
- `girlsavior-expedition-world-assembly` is authored for GirlSavior using Epic's documentation, UE 5.9 headers and the project roadmap. [Kevin Buckley's reference skill and reviewed revision](https://github.com/kevinpbuckley/unreal-engine-skills/tree/4cc51e6fa4a277f846ae2c5771a5ac7743e491a8/skills/core/ue-levels-and-world-partition)
- The three project-local Unreal audio authoring skills carry MIT notices. [Audio source](https://github.com/koshimazaki/UE-AUDIO-MCP/tree/898aca64be83f7aa2183c5ca863c5be52c43baed/.claude/skills)
- User Codex skills include technical skills from Quod Soler and Kevin Buckley. [Quod Soler](https://github.com/quodsoler/unreal-engine-skills/tree/main#available-skills) · [Kevin Buckley](https://github.com/kevinpbuckley/unreal-engine-skills/tree/4cc51e6fa4a277f846ae2c5771a5ac7743e491a8/skills/core)
