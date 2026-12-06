---
name: girlsavior-ui-polish
description: Use when polishing or reviewing the look, motion, and interaction feedback of existing or specified GirlSavior Unreal UMG menus, HUD, overlays, rewards, or dialogue UI, especially when they feel generic, busy, sluggish, flat, or overanimated.
---

# GirlSavior UI polish

Make the primary action easy to see and give it an immediate, recognizable response. Use the owning screen rules, the [visual direction](../../../Docs/GameDesign/VisualDirection.md), and the relevant [playtest card](../../../Docs/OpenItems/Index.md). Use [UI design](../gamedev-ui-designer/SKILL.md) for layout, [UX design](../gamedev-ux-designer/SKILL.md) for flow, and [HUD design](../gamedev-hud-engineer/SKILL.md) for in-play information priority.

## Polish the screen

1. Capture the normal entry and the state the player needs to read. Name the task and the first thing the player should notice. Compare at the intended screen size with real text, art, and game state.
2. Remove redundant labels or repeated framing when they compete with that task. Use spacing, alignment, typography, and contrast to group related information. Give the screen character through a project reference, such as a meaningful Camp material or a heroine portrait. Use [art direction and readability](../girlsavior-art-direction-and-readability/SKILL.md) when the screen needs a stronger visual language.
3. Give focus an immediate, recognizable state independent of selection. Keep hover and focus quiet under rapid navigation. A press can give brief acknowledgement, with a stronger cue when the action is accepted. A blocked action shows its reason. Reserve the strongest motion or sound for a meaningful outcome. Use [game feel and juice](../girlsavior-game-feel-and-juice/SKILL.md) when several events compete for attention.
4. Keep input, cancellation, and focus handoff responsive during motion. Let repeated input settle on the latest valid state by stopping or retargeting obsolete motion on the same property. Use a short opacity or render-transform change when it communicates continuity. Keep frequent navigation free of layout shifts or decoration that the player must wait through.

## Build and verify in Unreal

- Follow the [Unreal UI route](../../../Codex/UnrealSkills.md#ui-and-input) and the existing widget and style architecture. Use `ue-ui-umg-slate` for lifecycle, animation, and focus, and follow the project assignment to `unreal-ui-ux` for live implementation. Drive cosmetic updates from existing UI events and state. Use UMG animation tracks when they fit the widget, and keep focus and selection readable if motion is skipped.
- Compare equivalent states with [visual review](../girlsavior-visual-review/SKILL.md). In Play In Editor (PIE), use the normal entry, representative screen sizes and supported inputs. Exercise fast focus changes, confirm, Esc during motion, reopening, long strings, and relevant locked, empty, or populated states. Use [accessibility](../gamedev-accessibility-specialist/SKILL.md) for visible focus, color-independent cues, and the supported motion and sound settings. Check the interaction with sound muted.
- For in-play UI, compare quiet use with competing world cues such as an enemy warning during loot and support feedback. Keep the primary decision readable with sound muted. Use the [HUD skill](../gamedev-hud-engineer/SKILL.md) to reconsider a redundant signal or move details to a contextual display.
- Record what became clearer or more responsive and which checks ran. A still frame supports a layout observation. Verify timing and interruption in live play, and profile under representative load when making a performance claim.

[Worked example: Expedition Board](references/expedition-board.md)
