# Game design skill routing

Use this guide when deciding or reviewing what players do, what choices they have, and what they see, hear or feel as a result. Open the skill closest to the decision. Add a second skill when the task also needs a decision in its area.

Start with the owning mechanic and any playtest card that bears on the task. Use the [documentation index](../Docs/README.md) when the mechanic is unfamiliar. Treat untested values and player reactions as hypotheses. [Open-item index](../Docs/OpenItems/Index.md)

## Mechanics, progression and playtests

Use `game-designer` for a concept, mechanic, progression or economy that spans several systems, and for choosing what a prototype or playtest needs to prove. Use the specialist below when the question is about a specific part of play. Keep player-facing rules and tuning in the owning mechanic document.

## Combat design

| Task | Skill |
| --- | --- |
| Define how an attack, weapon, enemy, dash, support ability or build works, including counterplay and balance | [girlsavior-combat-design](../.agents/skills/girlsavior-combat-design/SKILL.md) |
| Choose enemy combinations, approach timing, wave pressure and combat pacing around expedition objectives | [girlsavior-encounter-design](../.agents/skills/girlsavior-encounter-design/SKILL.md) |
| Design or audit responsiveness, impact, enemy warning readability or competing combat cues | [girlsavior-combat-feel](../.agents/skills/girlsavior-combat-feel/SKILL.md) |

Use combat design for changes to actual timing, movement, damage or control. Use combat feel for the signals and sensations that communicate the outcome. For example, define what a shot does to an enemy with combat design, then use combat feel to pick which recoil, sound and hit reactions communicate that result during a wave.

## Level design

Use [level-design](../.agents/skills/level-design/SKILL.md) for room geometry, sightlines, branch pacing, extraction paths and blockout reviews. Read the [GirlSavior expedition rules](../.agents/skills/level-design/references/girlsavior-expeditions.md) when designing or checking routes from prepared room modules. Add [encounter design](#combat-design) when the work also decides which enemies approach and when. For placing modules, room joins and runtime loading, use the [Unreal room assembly route](UnrealSkills.md#expedition-room-assembly).

## Expedition puzzle design

Use [girlsavior-puzzle-design](../.agents/skills/girlsavior-puzzle-design/SKILL.md) for the puzzle rule, player inference, clues, difficulty, recovery and feedback. Add [level design](#level-design) when the puzzle changes the room or route. [Expedition puzzle rules](../Docs/GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md) · [Puzzle playtest](../Docs/OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md)

## Visual novel and heroine progression

Use the [visual novel mechanic](../Docs/GameDesign/Mechanics/VisualNovel/VisualNovel.md) for what the player can read, choose and resume. Use the [UI, UX, HUD and accessibility route](#ui-ux-hud-and-accessibility) for text legibility, focus and how the player moves through choices or menus. For prerequisites and consequences across heroine scenes, requests or expeditions, use [`game-quest-narrative-architect`](../.agents/skills/game-quest-narrative-architect/SKILL.md) with the owning mechanic. For building scene playback, dialogue branches or their connection to Unreal, use the [visual novel and narrative implementation route](UnrealSkills.md#visual-novel-and-narrative).

## UI, UX, HUD and accessibility

| Task | Skill |
| --- | --- |
| Define player flows, onboarding, navigation, feedback after a choice, or back and cancel behavior | [gamedev-ux-designer](../.agents/skills/gamedev-ux-designer/SKILL.md) |
| Design screen layout, typography, icons, spacing, visual states or the UMG handoff | [gamedev-ui-designer](../.agents/skills/gamedev-ui-designer/SKILL.md) |
| Decide what the HUD shows, when it appears, how long it stays and what takes priority | [gamedev-hud-engineer](../.agents/skills/gamedev-hud-engineer/SKILL.md) |
| Review subtitles, text scale, color independence, remapping, focus barriers or flashing effects | [gamedev-accessibility-specialist](../.agents/skills/gamedev-accessibility-specialist/SKILL.md) |

Use the project's target displays, input devices and art direction. For the Expedition Board, cover the intended focus, movement, Esc and draft-selection behavior. Use the [Unreal UI and input route](UnrealSkills.md#ui-and-input) for wiring and PIE checks. [Art direction](../Arts/README.md) · [Camp interaction playtest](../Docs/OpenItems/GS-019-CampInteractionPlaytest.md)

## Concept art and visual review

Use [girlsavior-visual-review](../.agents/skills/girlsavior-visual-review/SKILL.md) when the first representative concept is ready for review, before choosing it as a reference or handing it to Unreal. Also use it for an explicit visual polish or unslop pass on an existing concept.

When replacing a concept or reference, follow the [artwork archive rules](../Arts/README.md#archiving-superseded-artwork).

| Concept | Review |
| --- | --- |
| UI or HUD | Check whether the player can find the main action, compare what matters, and understand the state shown. Use the relevant [UI, UX, HUD or accessibility skill](#ui-ux-hud-and-accessibility) for its design. |
| Room, environment or gameplay view | Check whether the focal point, route, and GirlSavior-specific details read at the intended scale. Use the [visual direction](../Docs/GameDesign/VisualDirection.md) and the owning design. |

When the concept is playable, check the relevant state in Play In Editor. [Unreal UI review](UnrealSkills.md#ui-and-input) · [Unreal gameplay visual review](UnrealSkills.md#gameplay-visual-review)

## Audio design

Use [gamedev-audio-designer](../.agents/skills/gamedev-audio-designer/SKILL.md) to define what a sound cue, ambience, music layer or mix communicates in play. Give the cue a purpose, character, onset, priority and repetition behavior. For a combat impact or warning, use [combat feel](#combat-design) when sound must work alongside animation, VFX, camera and HUD. Check warnings with competing sounds and verify that the visual cue works with sound muted. Use the [Unreal audio route](UnrealSkills.md#audio-authoring) to build or wire the sound. [Attack readability playtest](../Docs/OpenItems/GS-028-EnemyAttackFeedbackPlaytest.md)

## Visual effect design

Use `rng-vfx` to design the silhouette, value, timing, motion and payoff of an individual in-world cue. Use [combat feel](#combat-design) or [puzzle design](#expedition-puzzle-design) when deciding what the cue should communicate within the interaction. Check the effect in the gameplay camera with the base Torch and during overlapping cues. Use the [Unreal VFX route](UnrealSkills.md#visual-effects-and-materials) for materials, Niagara and lighting. [Visual direction](../Docs/GameDesign/VisualDirection.md) · [Attack readability playtest](../Docs/OpenItems/GS-028-EnemyAttackFeedbackPlaytest.md)

## From design to Unreal

When an Unreal task changes the player-facing outcome, use the matching design skill to establish that outcome, the events and cues that express it, and what to observe in play. For example, choose the impact and warning priorities with combat feel before selecting Niagara, audio or camera techniques. If the mechanic already specifies the requested behavior, use it as the design handoff and open the relevant implementation skill. [Unreal skill routing](UnrealSkills.md) · [Technical implementation rules](../Docs/Technical/ImplementationRules.md)

## Skill sources

- `girlsavior-visual-review` adapts task-first review and before-and-after comparison for GirlSavior concept art and playable scenes. [unslop-anything](https://github.com/erkamyaman/unslop-anything)
- `girlsavior-combat-design`, `girlsavior-encounter-design` and `girlsavior-combat-feel` are authored for GirlSavior. GameStack informed readable counterplay, feedback priorities and balance comparisons. Open Game Skills informed action phases, control rules and repeated cues. Roguelike Game Designer informed role combinations, build synergies and pressure budgets. Game Juice informed the event-based audit. [GameStack](https://github.com/rondorkerin/gamestack) · [Open Game Skills](https://github.com/jammyfu/open-game-skills) · [Roguelike Game Designer](https://github.com/Hanjo92/roguelike-game-designer-skill) · [Game Juice](https://github.com/m4bwav/game-juice)
- `girlsavior-puzzle-design` uses the local Level Design references for construction and verification, Puzzle Design for teaching through play, Casual Puzzle Skills for responsive cues and expressive reactions, and Game Design Agent Skills for prototype checks. [Local Level Design](../.agents/skills/level-design/SKILL.md) · [Puzzle Design](https://github.com/omer-metin/skills-for-antigravity/tree/main/skills/puzzle-design) · [Casual Puzzle Skills](https://github.com/Gvindor/casual-puzzle-skills#skills) · [Game Design Agent Skills](https://github.com/qiuaoru-coder/game-design-agent-skills)
- Project-local `level-design` uses the MIT-licensed upstream revision `4f1e0ca6420619bc9d5ba7a10bfffe2b5c69ae76`. When updating it, carry forward the GirlSavior reference, worked route and link from `SKILL.md`, then rerun the example. [Installed upstream revision](https://github.com/Scouten2/LevelDesignSkill/tree/4f1e0ca6420619bc9d5ba7a10bfffe2b5c69ae76)
- The local UX, UI, HUD, accessibility and audio design skills are adapted from the upstream gamedev skills under MIT. `rng-vfx` is installed as a user skill. [Game design source](https://github.com/bindaksu/gamedev-skills/tree/1ec60d3ba6585021c8d16a5c6db77c8c14425d9e/skills) · [RNG VFX](https://github.com/MRRengi/rng-vfx/tree/0a76ccf6e853e69d36f7ff29a94bfac5a7ea4631/skills/rng-vfx)
