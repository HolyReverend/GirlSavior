---
name: girlsavior-game-feel-and-juice
description: Use when designing or reviewing project-wide GirlSavior game feel, responsiveness, and audiovisual feedback for actions, interaction, traversal, puzzles, loot, extraction, rewards, or overlapping feedback across systems.
license: MIT
---

# GirlSavior game feel and juice

Trace what the player does, when the game accepts it, what actually changes, and what signals the result. A satisfying response makes the real outcome easier to understand. Use the owning mechanic and its [playtest card](../../../Docs/OpenItems/Index.md) to establish the behavior and test conditions.

1. Reproduce the moment at the normal camera and pace. When a response feels late or unreliable, check input acceptance and the authoritative gameplay outcome first. Record a suspected control, timing, or frame-time problem against its owning system. Visual and audio accents follow the approved rules and timing.
2. List the events in play order. For each, record the accepted trigger, what players must understand, how often it happens, the first visible or audible cue, and what can overlap it. Flag cues that announce the same event twice, compete with a stronger signal, or announce success before it happens.
3. Match intensity to frequency and consequence. Routine movement or pickups need a small, quick response. A significant state change earns a distinct shape, motion, or sound. A rare milestone can carry a longer payoff if it leaves the player free to act when the rules allow. Give immediate readable acknowledgement, followed by any optional accent.
4. Exercise repeated and overlapping events. Give hazards, required movement, and actionable warnings priority. Shorten, merge, or suppress optional presentation when repetition makes it noisy. Keep essential information available without sound or hue and with supported motion or flash reductions. Pure polish preserves simulation time and input rules.
5. Compare the same action before and after at real gameplay pace. Check ordinary use, rapid repetition, and representative overlap. Record the observed cue, what players could infer from it, and any timing or playtest evidence still needed. Use profiling for performance claims.

**Example.** During a resource expedition, frequent ordinary pickups can use a compact loot-feed update and a short local cue. When extraction becomes available, make the ready state recognizable during movement and in danger. After a successful extraction, the results can deliver the stronger audiovisual accent once the outcome is confirmed. Compare this with a busy room where loot, warnings, and the ready cue appear together. [Loot and extraction rules](../../../Docs/GameDesign/Mechanics/Expeditions/ExpeditionReturn.md)

Use [combat feel](../girlsavior-combat-feel/SKILL.md) first for weapon response, hits, and enemy warnings. Use [UI polish](../girlsavior-ui-polish/SKILL.md) for UMG microinteractions, [audio design](../gamedev-audio-designer/SKILL.md) for the sound itself, and the [Unreal player-facing route](../../../Codex/UnrealSkills.md#player-facing-changes) for implementation.

Adapted for GirlSavior from [GameStack game-feel-and-juice](https://github.com/rondorkerin/gamestack/tree/main/plugins/gamestack/skills/game-feel-and-juice). [MIT notice](LICENSE.txt)
