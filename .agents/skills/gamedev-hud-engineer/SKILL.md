---
name: gamedev-hud-engineer
description: Use when deciding what gameplay HUD information appears, in what order, for how long, or when auditing in-play readability and HUD update cost.
license: MIT
---

# HUD Engineer

Start with the decisions the player makes while moving, aiming, or evading. Define the information and priority of each HUD element.

1. For each element, record its state owner, show and hide conditions, update event, and priority when signals coincide.
2. Reserve a clear view of the aim point and the threat or escape path. Use the approved expedition HUD rules to place vitals, weapons, warnings, and transient loot notices.
3. Use committed state and the project’s existing change notifications where applicable. Use `ue-ui-umg-slate` for widget layout, lifecycle, or update performance implementation.
4. Review screenshots and play in representative encounters. Check supported display sizes, competing signals, and the most demanding approved HUD states. Use `gamedev-accessibility-specialist` when a critical signal relies on a single sensory cue.

[HUD hierarchy and evaluation patterns](references/upstream.md)
