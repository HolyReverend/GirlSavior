---
name: girlsavior-puzzle-design
description: Use when inventing or reviewing GirlSavior expedition puzzles, including puzzle rules, difficulty, hints, solvability, retries, puzzle juice, or comic reactions to player actions. Use level-design for route layout and room flow.
---

# GirlSavior puzzle design

A puzzle offers a choice the player can reason about. A short required obstacle can instead teach or confirm one simple rule. In both cases, the room should show what changed and where to look or act next. Juice is the sensory response that makes those changes clear and satisfying.

Start with [Expedition Puzzles](../../../Docs/GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md) and the relevant puzzle's design page. Use [GS-037](../../../Docs/OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md) for the pending in-game checks. Treat timing and difficulty targets in the design as hypotheses until tested. Flag proposals that change an existing puzzle's role or rules. Write player-facing design in plain Russian.

## Fit the encounter to the expedition

- **Blocking puzzle.** Use tier I, one readable rule and at most two meaningful actions. The working target is 5–20 seconds. Verify a walk-and-interact solution with the dash unavailable and independent of equipped weapons or support heroines. Keep the clue repeatable, the error recoverable, and the return path to early extraction open before solving. Confirm every forward route to the objective crosses the intended gate.
- **Side puzzle.** Use a branch or alcove the player can skip and leave in any puzzle state. Tier I introduces a rule. Later variants can develop or combine familiar rules, or add memory, timing or aim if that is the intended skill. The working target for hard variants is 30–60 seconds including inspection and attempts. Signal the detour and its reward before entry.
- **Room contract.** Use the current design for enemy interruptions, compatible layouts, chest rewards and checkpoint ownership. The puzzle spawns no waves. An active pursuer pauses puzzle interaction with a clear reason. Define what progress survives an interruption or ordinary return and what loading restores from the checkpoint. Check the three reward states: unsolved with no chest, solved with a closed chest, and opened with loot credited once. Keep the chest out of the route and the final exit subject to the mission objective.

## Design or diagnose the rule

1. Write the player's goal, the rule to learn, and the expected thought in one line each. For a review, name where the player gets stuck: seeing the goal or verb, understanding the rule, drawing the inference, or executing a known answer. Use observed behavior when available.
2. Generate variants by combining two existing verbs or objects, making the obvious move teach why it fails, or changing what a familiar prop does under an already taught condition. For a puzzle built around an insight, start from the key move and build the smallest convincing setup around it. Trace why the player would try it using information visible before the move. For a short required beat, prefer a clean demonstration of one rule.
3. State the start, allowed actions and their outcomes, the solve condition, and the cost and recovery path for mistakes. Teach first through a safe example or immediate local response. Ramp one source of difficulty at a time where practical. In a variable route, teach prerequisites in the room unless the route guarantees earlier exposure. For hints, orient the player to the goal, then point at the relevant object or relationship, then offer the next move when needed. Provide a replayable direct hint for a blocker.
4. Choose the smallest layout and prop set that carries the inference. Remove extra steps that only add running, repeated inputs or exhaustive guesses. Accept plausible alternate orderings that preserve the intended lesson and route rules. Mark weapon and support interactions explicitly when exposure to them could change reachable states.

For a new mechanic or several tiers, consult [Puzzle Craft](../level-design/references/puzzle-craft.md) and [Puzzle Sequencing](../level-design/references/puzzle-sequencing.md). For a single review or polish pass, go straight to the failing moment.

## Give each outcome a readable response

Describe the action or event, what the player must understand, the effect they can perceive, and what happens on repeat. Cover the events that exist in the puzzle: available or blocked input, accepted action, partial progress, miss or reset, solved, and reward. Use [Puzzle Juice](references/puzzle-juice.md) to design or audit the cues. Start with a visible cause and effect in the expedition camera with the base Torch, sound off, and without relying on color. Keep failure informative and play the stronger payoff at the actual state change. Use project [audio](../../../Codex/UnrealSkills.md#audio-design-and-authoring), [VFX](../../../Codex/UnrealSkills.md#visual-effects-and-materials) and [accessibility skills](../../../Codex/UnrealSkills.md#ui-and-ux-design) when authoring those elements.

## Verify the design

- When a puzzle combines existing rules, trace each rule on its own and then the allowed combination. Check that the player can see which action changed the outcome and that the combination preserves any required gate, recovery and reward rules. Use [onboarding](../girlsavior-onboarding/SKILL.md) when prerequisites span rooms or a first expedition.
- Trace a valid path from each supported initial state and approach. Try a plausible wrong action, alternate action order, repeated inputs, bypass, exit and return, and reset or combat interruption where applicable. Classify shortcuts by whether they preserve the intended inference and route gate. A reachable dead end needs a clear reset or an approved exit. For finite discrete rules, enumerate states or use a matching solver when it adds confidence. For physical or camera-dependent interactions, use a graybox or in-game check. See [Puzzle Verification](../level-design/references/puzzle-verification.md).
- Watch a first-time player encounter the room without coaching. Record time to first meaningful action, time to solve or leave, repeated mistakes, hints, and what the player thinks the response meant. Replay with a second layout or repeated attempts when relevant. For juice, check that players identify the changed object and outcome during normal play and can keep acting when reactions overlap or are reduced. Use the weakest assumption to choose the cheapest decisive check.
- Right-size the deliverable. A concept names the role, player insight, representative sequence and first test. A spec also records state transitions, cues, recovery and acceptance. A review leads with the biggest observable problem, its consequence and a concrete revision. Label traces as design checks and report actual playtests separately. For implementation, use the [project rules](../../../Docs/Technical/ImplementationRules.md).
