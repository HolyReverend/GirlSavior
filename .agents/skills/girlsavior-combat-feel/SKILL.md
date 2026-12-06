---
name: girlsavior-combat-feel
description: Use when designing or reviewing GirlSavior combat juice, perceived input response, impact or recoil feedback, enemy warning readability, or competing in-combat cues.
---

# GirlSavior combat feel

Own what the player can feel, see and hear between intent and outcome. Improve the response to a real event and protect the cues the player needs to make the next move. Use [combat design](../girlsavior-combat-design/SKILL.md) for changes to action timing, dash protection, damage or control. Use [encounter design](../girlsavior-encounter-design/SKILL.md) when the problem is the timing or combination of real threats.

Read the relevant source of truth. Start with [shot feedback](../../../Docs/GameDesign/Mechanics/Weapons/ShotFeedback.md), [enemy attacks and hero reactions](../../../Docs/GameDesign/Mechanics/Encounters/EnemyAttackFeedback.md), [death feedback](../../../Docs/GameDesign/Mechanics/Encounters/DeathFeedback.md), or [expedition upgrade feedback](../../../Docs/GameDesign/Mechanics/Encounters/UpgradeCombatFeedback.md). Keep the [gameplay camera](../../../Docs/GameDesign/Mechanics/Player/GameCamera.md) and [base Torch](../../../Docs/GameDesign/Mechanics/Expeditions/Torch.md) as the main viewing conditions.

## Make the moment clear and satisfying

1. Trace input or trigger, permitted action, contact, resolved outcome, and recovery. If an action feels slow or unreliable, check input acceptance, aim, actual fire cadence, and event timing before adding effects. Distinguish a cooldown rejection from a real shot. Use the resolved outcome to differentiate barrier contact, health loss and a kill.
2. Name what the player must learn from the cue. Show an enemy's preparation, shape and boundary of danger, committed direction, and end of threat at the corresponding gameplay states. Pose, outline, movement or pattern should still carry the warning with sound off and without relying on color. Keep the escape path readable through cover, shadows and friendly effects.
3. Start an ordinary response close to its source or contact. Give a manual shotgun volley a single distinctive muzzle, sound and recoil accent. Keep pellet traces readable. When grouping cosmetic contacts, group identical outcomes on the same target in the same volley. Preserve the separate reads of another enemy, a block, a body hit or a wall hit. Keep barrier break, first health loss, threat cancellation and kill signals distinguishable. Keep common automatic support accents short and local.
4. Give enemy warnings and safe movement first claim on the frame and the mix. Let essential state changes and the player's aim and action read next. Reduce large, bright or persistent optional layers during overlap. Keep the current calm shot camera as the baseline. Test a camera accent separately for a rare beat. For an apparent pause, try holding a local cosmetic pose. Keep the simulation clock, controls and threat windows identical across presentation settings. Route a proposal for real time dilation or action lock to combat design.

## Audit and validate

For defeat and return, trace the last actionable cue, the cause of defeat, the committed result and what the player can do next. Check that the results communicate retained and lost rewards under the existing [return rules](../../../Docs/GameDesign/Mechanics/Expeditions/ExpeditionReturn.md). Compare defeat with a successful early return where they could be confused. [Return playtest](../../../Docs/OpenItems/GS-015-ExpeditionReturnPlaytest.md)

Use the [feedback audit](references/feedback-audit.md) for existing mechanics, several overlapping cues, or a detailed handoff. Design from visual and audio evidence at actual gameplay size. Compare isolated inputs with a mixed room during rapid fire and automatic support. Repeat with sound muted, no dependence on hue, and supported motion or flash reductions. A code trace can establish triggers. In-game observation is needed for legibility and perceived impact.

Use the [audio](../../../Codex/UnrealSkills.md#audio-design-and-authoring), [VFX](../../../Codex/UnrealSkills.md#visual-effects-and-materials), and [HUD or accessibility](../../../Codex/UnrealSkills.md#ui-and-ux-design) skills for their respective assets and presentation details. Verify against the existing playtest for [shots](../../../Docs/OpenItems/GS-027-ShotFeedbackPlaytest.md), [enemy attacks](../../../Docs/OpenItems/GS-028-EnemyAttackFeedbackPlaytest.md), [death](../../../Docs/OpenItems/GS-029-DeathFeedbackPlaytest.md) or [upgrade effects](../../../Docs/OpenItems/GS-032-ExpeditionUpgradesPlaytest.md).
