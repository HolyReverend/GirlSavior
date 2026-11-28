---
name: gamedev-ui-designer
description: Use when designing or reviewing the visual layout, typography, icons, spacing, readable states, or Unreal UMG handoff of a game screen.
license: MIT
---

# Game UI Designer

Use the current mechanic, art direction, and existing widget as references. Start from the screen’s most important action and information.

1. Define the screen’s visual hierarchy, grid, spacing, type roles, and icon meaning. Identify which decisions follow from the current art direction and which need a mockup.
2. Specify the states the task needs. For an Expedition Board card, include available, locked with a reason, completed, selected, and focused if those states are in scope.
3. Write the UMG handoff with container behavior, alignment, DPI scaling, wrapping, and formats for longer localized strings. Use supported resolutions and input methods from the project.
4. Review the layout with representative game art and the full range of real content. Include the largest text or values and a visible focus state when applicable.

Use `gamedev-ux-designer` for the player’s path through screens and `ue-ui-umg-slate` for implementation. [Layout, component, and handoff examples](references/upstream.md)
