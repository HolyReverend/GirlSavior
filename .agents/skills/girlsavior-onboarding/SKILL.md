---
name: girlsavior-onboarding
description: Use when designing or testing how a first-time GirlSavior player discovers Camp, the Expedition Board, the Torch, threats, objectives and extraction, or learns any unfamiliar mechanic through play.
license: MIT
---

# GirlSavior onboarding

Teach the next action when the player has a reason to use it. Start from the current [New Game entry](../../../Docs/GameDesign/Mechanics/Interface/GameMenus.md#главное-меню), [Camp interaction](../../../Docs/GameDesign/Mechanics/Camp/CampInteraction.md), and the owning mechanic. Check [GS-019](../../../Docs/OpenItems/GS-019-CampInteractionPlaytest.md) for first-visit observations. [GS-044](../../../Docs/OpenItems/GS-044-OpeningSequence.md) owns the decision on which pre-Camp events the player sees or plays.

1. Name the behavior the player should discover, the prerequisite knowledge, and what they should be able to do unaided later. Sequence only the prerequisites the route actually guarantees. In a variable layout, provide an introduction where a newly required action can first appear.
2. Introduce one unfamiliar rule in a readable, low-pressure moment with immediate feedback and a recoverable mistake. Let the player apply it in a simple task before asking them to combine it with danger, a second rule, or a time-sensitive choice. Keep hints close to the action and available again when needed. Use the project's world cues, feedback and help conventions.
3. Watch a first visit without giving the answer. Record the first cue seen, first relevant action, hesitations, wrong actions and their recovery, help used, and whether the same player later applies the rule without prompting. Distinguish noticing a cue, understanding it, and executing the action. Run a familiar-player repeat to assess how much the teaching adds to normal play.
4. Fix the earliest missing prerequisite, hidden cue or confusing consequence. Exercise both repeat and recovery paths where relevant, including leaving and re-entering, changing route or failing a first attempt. Report design traces, scripted checks, and uncoached player observations separately.

**Example.** Start a first-time session in the current Camp. Observe how the player finds the Expedition Board and explains the chosen mission, then follow their first expedition to the first threat and an available return point. Check what tells them the Torch matters, what the threat warning asks them to do, and how they tell that an early return will leave the objective unfinished. An isolated prompt test gives evidence about the prompt. The uncoached route gives evidence about discovery and later use. [Board rules](../../../Docs/GameDesign/Mechanics/Camp/ExpeditionBoard.md) · [Return rules](../../../Docs/GameDesign/Mechanics/Expeditions/ExpeditionReturn.md) · [First expedition checks](../../../Docs/OpenItems/GS-006-ExpeditionPacing.md)

Use [UX design](../gamedev-ux-designer/SKILL.md) for menu paths, [puzzle design](../girlsavior-puzzle-design/SKILL.md) for clues and rule teaching in one room, [encounter design](../girlsavior-encounter-design/SKILL.md) for enemy introduction under pressure, and [expedition pacing](../girlsavior-expedition-pacing/SKILL.md) to review the full journey.

Adapted from [GameStack onboarding-and-teaching](https://github.com/rondorkerin/gamestack/tree/0419358df31455e63820bdd89f3c5b446665f604/plugins/gamestack/skills/onboarding-and-teaching). [MIT notice](LICENSE.txt)
