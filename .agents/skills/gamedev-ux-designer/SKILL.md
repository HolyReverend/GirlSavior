---
name: gamedev-ux-designer
description: Use when designing or auditing player flows, menu navigation, onboarding, feedback after a choice, or back, cancel, and recovery behavior in a game.
license: MIT
---

# Game UX Designer

Start from what the player wants to do and the information they have at that point. Use the owning mechanic and its playtest card.

1. Map the entry point, decisions, available actions, immediate feedback, and exit. Include failure, cancellation, and resuming a partial selection if the task changes them.
2. Record the input, focused control, and game state at transitions that affect play. For the Expedition Board, distinguish backing out of preparation from closing the Board. Preserve or clear the draft according to the mechanic.
3. Check the flow with realistic player tasks. Record the step where a player needs a prompt or chooses an unintended action. A first-visit playtest requires a player without a walkthrough.

Use `gamedev-ui-designer` for visual work and `ue-ui-umg-slate` for implementation of widgets and focus. [Flow, research, and audit templates](references/upstream.md)
