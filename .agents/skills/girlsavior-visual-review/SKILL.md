---
name: girlsavior-visual-review
description: Use when reviewing or unslopping GirlSavior UI or HUD concepts, environment concept art, or designing or reviewing the visible layout, states, and gameplay presentation in Unreal.
---

# GirlSavior visual review

Review a specific player-facing moment. Identify what the player needs to see, understand, or do first and what makes the screen or scene recognizably GirlSavior.

## Choose the point of review

| Point | Start here |
| --- | --- |
| Game design or concept art | Review the first representative UI, HUD, room, or gameplay concept before choosing a direction or handing it to Unreal. Also use for a requested polish pass on an existing concept. Read the owning design and [visual direction](../../../Docs/GameDesign/VisualDirection.md). |
| Unreal UI | Use when designing a new or materially revised player-facing UMG layout or state. Establish the priority and state cues before building, then review the representative widget in Play In Editor (PIE). Use the [UI and input route](../../../Codex/UnrealSkills.md#ui-and-input) for implementation checks. |
| Unreal gameplay view | Use when reviewing the first playable presentation or a change that could alter what the player notices in a room or encounter. Check the combined environment, camera, lighting, HUD, and effects from the player view. Use the [Unreal gameplay visual review route](../../../Codex/UnrealSkills.md#gameplay-visual-review). |

For an isolated widget, effect, material, or technical fix, use its existing route. Add this review when its player-facing context needs checking. A change to an internal callback with identical visible behavior stays on the technical route.

## Review and adjust

1. **Name the moment.** Use the actual mechanic, approved art direction, and relevant playtest card. State the task in concrete terms, such as comparing three upgrades and confirming one, or finding where to dodge during a charge.
2. **Look at the baseline.** Inspect the current concept at its intended display scale, or reproduce a representative state in PIE. Find what competes with the player's task. Prioritize a missed action, threat, or misleading state before visual polish. Label hypotheses that need a live check.
3. **Make the smallest authorized change.** For UI, consider alignment, spacing, meaningful labels, or quieter decoration. Preserve the project's established cues, including rarity shapes and labels. For a room, simplify competing detail or clarify a distinctive prop while preserving the approved route and theme. During gameplay, adjust the competing layer first and preserve warning timing and gameplay rules. Recommend changes without editing when the request is a review.
4. **Compare like with like.** For PNGs, compare equivalent views and check the visible labels, values, focal point, and approved details. For PIE, match the state, camera, and settings. For generated content, record the fixture or seed and resolved layout, the approach, base Torch when relevant, and the event or effect overlap. If the task changes layout or seed, identify that variable in the comparison. Record the observed result and the limits of the check. A screenshot supports a visual observation. Input and timing claims require observing the behavior in the running game. Performance claims require profiling.

## Checks by subject

- **UI and HUD.** Read the owning spec, then follow [UI, UX, HUD and accessibility](../../../Codex/GameDesignSkills.md#ui-ux-hud-and-accessibility) for the actual issue. In PIE, exercise the changed flow with supported input and representative screen sizes and values. For upgrade choice, distinguish keyboard focus from selection, show the preview before applying, and compare the preview with the applied result. Use [GS-032](../../../Docs/OpenItems/GS-032-ExpeditionUpgradesPlaytest.md).
- **Room concept.** Read [Abyss room design](../../../Docs/GameDesign/Mechanics/Expeditions/AbyssRoomDesign.md). Check whether the image suggests the room's use, heroine, spatial anomaly, and route. On Storm Mooring, a clear connection between the puddle and ring supports the idea. Upward motion and route legibility with the Torch need a playable check.
- **Gameplay view.** Compare a quiet traversal moment and the relevant overlap when both matter. Use the expedition camera and base Torch as the baseline for the Abyss. For example, when a charge warning overlaps support and loot feedback, check whether the player can see the danger boundary and a route to safety in time. Keep the warning clear as secondary effects play. Use [enemy attack feedback](../../../Docs/GameDesign/Mechanics/Encounters/EnemyAttackFeedback.md) and [the combat feel skill](../girlsavior-combat-feel/SKILL.md) when combat cues compete.

Return the finding, its effect on the player's task, the smallest useful change, and the evidence for the result. Name any needed live check as pending when the available evidence is static.

The review approach is adapted for GirlSavior from [unslop-anything](https://github.com/erkamyaman/unslop-anything), with the project's visual direction and playtest criteria as the basis for decisions.
