---
name: girlsavior-combat-design
description: Use when designing or tuning GirlSavior player actions, weapons, enemy attacks and kits, dodge or hit reactions that change gameplay, heroine support, combat builds, or damage and control balance.
---

# GirlSavior combat design

Own the rules of an action, a combatant, or a loadout. A useful design tells the player when to choose the action, what it costs, and what they can do next. Use [encounter design](../girlsavior-encounter-design/SKILL.md) for which enemies appear together and when. Use [combat feel](../girlsavior-combat-feel/SKILL.md) for how the player perceives an outcome.

Start with the closest owning mechanic. Read [weapons and their roles](../../../Docs/GameDesign/Mechanics/Weapons/Weapons.md), [enemy roles](../../../Docs/GameDesign/Mechanics/Encounters/EnemyTypes.md), [dash](../../../Docs/GameDesign/Mechanics/Player/CharacterCharge.md), or [heroine support](../../../Docs/GameDesign/Mechanics/Heroines/HeroineSupport.md) as relevant. Use current project terms. Label changes to those rules and numerical values as proposals until accepted.

## Design the decision and the response

- **Weapons and player actions.** Name the target and situation, useful range, timing or positioning trade-off, and what the player gives up. Compare the new option to the pistol, shotgun or assault rifle in the situations they are meant to own. Define intent acceptance, actual action, recovery and the legal movement, aim, dash, switch or cancel options during each phase. Follow the [shooting rules](../../../Docs/GameDesign/Mechanics/Weapons/CharacterShootSystem.md) for cooldown ownership and existing interruptions.
- **Enemy kit and counterplay.** Identify the behavior the enemy makes the player change. Give each basic enemy a single distinct attack and response. Describe preparation, aiming or target commitment, danger area and duration, recovery, and a viable response with the dash unavailable. Specify when aim locks and what cancels a pending attack or lets an already released threat continue. Hand off which facts the cue must expose to combat feel.
- **Hit and control rules.** Specify the unit of damage and control separately. A pellet, a volley, a target reached by a chain and an entire cast can be different units. For a proposed lockout or displacement, define its trigger, per-target or per-action limit, refresh and stacking, control priority, recovery, clipping against walls and interactions with barrier, dash protection, death and uninterruptible states where applicable. Answer what the affected combatant can still do. Trace repeated hits at the fastest allowed cadence with automatic support active and look for a lock the target can never leave. A visual recoil or flinch belongs in combat feel when it leaves actions and position intact.
- **Support and builds.** State what a support effect rewards the player for doing, its trigger and source, eligibility, range, line of sight, active time, cooldown and conflicts. Start from the owning card's behavior for automated targeting and retargeting. Check solo utility and at least one real synergy or trade-off. Keep the established rule that damage from one automatic ability does not itself trigger another. Test that the player still has meaningful reasons to aim, move, dodge or switch weapons when support is strongest.

For interactions across attacks, support and environment, use a concrete trigger and legal state sequence. Check a single action, the permitted combination and the nearest failure case. State how the player can tell which interaction changed the outcome. Use [progression balance](../girlsavior-progression-balance/SKILL.md) when the choice spans upgrade cost, rewards or several missions.

## Tune against play scenarios

Use [Combat Balance](references/combat-balance.md) when comparing damage, survivability, sustained control or build synergies. Compare the current and proposed rules in the same room. Include the single-target and group cases that expose the action's role, and a repeat with the relevant support or card. Start a control evaluation with a target that survives the hit. A one-shot kill gives no evidence about recovery.

A handoff states the player decision, relevant phase timings or state transitions, effective counterplay, and the smallest comparison that could reject the proposal. Find the owning playtest in the [open-item index](../../../Docs/OpenItems/Index.md), such as [weapon identity and damage](../../../Docs/OpenItems/GS-017-WeaponPlaytest.md), [support interactions](../../../Docs/OpenItems/GS-018-HeroineSupportPlaytest.md) or [elite attacks](../../../Docs/OpenItems/GS-033-EliteEnemiesPlaytest.md). Label calculations, graybox observations and in-game results separately. For implementation, follow the [project rules](../../../Docs/Technical/ImplementationRules.md).
