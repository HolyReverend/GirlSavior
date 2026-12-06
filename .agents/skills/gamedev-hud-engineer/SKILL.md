---
name: gamedev-hud-engineer
description: Use when deciding what gameplay HUD information appears, in what order, for how long, or when auditing in-play readability and HUD update cost.
license: MIT
---

# HUD Engineer

Start with the decisions the player makes while moving, aiming, or evading. Define the information and priority of each HUD element.

1. For each signal, record the player decision, state owner, update event, show and hide conditions and overlap priority. Keep time-critical player-owned state stable, use a contextual cue for a transient change, attach a cue to its world object when that helps locate it, and put planning details on demand. Check that the player can still find the information when the object leaves the frame or the cue fades.
2. Reserve a clear view of the aim point and the threat or escape path. Use the [approved expedition HUD rules](../../../Docs/GameDesign/Mechanics/Interface/ExpeditionHUD.md) to place vitals, weapons, warnings, and transient loot notices.
3. Use committed state and the project’s existing change notifications where applicable. Use `ue-ui-umg-slate` for widget layout, lifecycle, or update performance implementation.
4. Review screenshots and play in representative encounters. Check supported display sizes and the most demanding approved HUD states. Reproduce an enemy warning during loot or support feedback and check that the warning and safe movement read with sound muted. Use `gamedev-accessibility-specialist` when a critical signal relies on a single sensory cue.

[HUD hierarchy and evaluation patterns](references/upstream.md) · [GameStack HUD and feedback](https://github.com/rondorkerin/gamestack/blob/0419358df31455e63820bdd89f3c5b446665f604/plugins/gamestack/skills/ui-ux-and-feedback/GUIDE.md)
