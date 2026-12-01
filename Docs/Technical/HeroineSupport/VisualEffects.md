# Heroine support visual effects

Give each effect a recognizable shape at the expedition camera's normal zoom under the base Torch. Keep the floor markings for enemy attacks readable during simultaneous activations. Shape and motion carry meaning with sound muted and when hues are hard to distinguish. [Visual direction](../../GameDesign/VisualDirection.md) · [Art references](../../../Arts/README.md) · [Ability rules](Abilities.md)

The support presenter spawns eight Niagara systems under `/Game/Art/VFX/Support`. Each uses a lightweight mesh emitter with an authored emissive silhouette. The extra systems depict the turret shot and the depleted barrier. The presenter places, repositions and retires components using the ability's confirmed state and game time. Tight world-depth contours preserve the silhouettes over the bright floor inside the base Torch. The turret shot cue plays `/Game/Audio/Combat/SW_RuneTurretShot` with combat attenuation. See the [execution record](ImplementationPlan.md#rescue-and-niagara-follow-up--2026-11-29) for verification.

## Required skills

Use `rng-vfx`, `ue-niagara-effects`, `ue-niagara-renderers-and-materials`, `ue-niagara-sequenced-effects`, `gamedev-accessibility-specialist` and `ue-pie-python`. Use `unreal-engine-skills-for-codex:unreal-mcp` to author and verify through the editor. Use `ue-material-graph-effects` for animated materials and `ue-audio-system` if wiring the turret cue. Other matching skills may be added. [Project routing](../../../Codex/UnrealSkills.md#visual-effects-and-materials)

## Cue sheet

Times and dimensions in this table are visual starting targets. Ability damage, duration and cooldown come from the confirmed runtime events.

Liora's game design briefs show the target look for a future art pass. [Static Trace reference](../../GameDesign/Mechanics/Heroines/Liora/StaticTrace.md#визуал) · [Chain Lightning reference](../../GameDesign/Mechanics/Heroines/Liora/ChainLightning.md#визуал)

Ida's target presentation uses two animated steampunk props. Keep the floating overdrive device with the drawn weapon while the passive is applied. Keep the turret model at the confirmed deployment point. Drive the mechanical action and accents from confirmed shots. A turret shot depicts one round and local contact using the recorded endpoints. [Overdrive model and motion](../../GameDesign/Mechanics/Heroines/Ida/MechanismOverdrive.md#визуал) · [Turret model and shot](../../GameDesign/Mechanics/Heroines/Ida/RuneTurret.md#визуал)

The two Ida rows below describe the current Niagara prototype.

Saira's target treatment uses a segmented floor ring for the support reserve and a hollow diamond above the hero while the seal is active. [Traveler's Barrier reference](../../GameDesign/Mechanics/Heroines/Saira/TravelersBarrier.md#визуал) · [Guardian Seal reference](../../GameDesign/Mechanics/Heroines/Saira/GuardianSeal.md#визуал)

| Ability | Start and shape | Hold and end | Niagara system |
| --- | --- | --- | --- |
| Liora · Static Trace | A cluster of short, cold violet zigzags grips the target's feet on a confirmed slow. Keep it within the enemy's footprint and leave the body legible. | One attached instance per slowed enemy. Repeated hits extend its life without re-spawning it. Fade over about 0.12 s when slow ends. Kill/retirement releases the attachment immediately. | `NS_SupportStaticTrace` |
| Liora · Chain Lightning | White core with a cool blue-violet rim, visibly forked and sharp. Draw each confirmed segment between its recorded endpoints. A brief spark on contact identifies who was hit. | Hold for about 0.10 s and fade over 0.10 s. Offset the second and third segment visually by 0.03 s each. It is a single resolved chain even if the flashes are staggered. | `NS_SupportChainLightning` |
| Ida · Mechanism Overdrive | A confirmed hero firearm discharge can play a small amber gear arc at the muzzle. The presenter queues it for 0.10 s. | One cue per eligible shot group, limited to once per 0.25 s across the hero's weapons. Normal firing cues still identify each shot. | `NS_SupportMechanismOverdrive` |
| Ida · Rune Turret | A stationary rune silhouette appears at the confirmed floor point. | The silhouette remains while deployed. Each confirmed shot queues a straight streak for 0.13 s and plays the turret sound. The presenter removes the deployment visual when the active state ends. | `NS_SupportRuneTurret`, `NS_SupportRuneTurretShot` |
| Saira · Traveler's Barrier | A thin segmented ring at the hero's feet with a bronze rim and cool interior. Pulse briefly on absorption and once as the pool refills. | Intact and depleted differ by shape. Show a linked ring while charged and two short open arcs while empty. Use the support pool's amount/cap; the vitals bar continues to report the current combined barrier. Attach to the hero. | `NS_SupportTravelersBarrier` |
| Saira · Guardian Seal | Draw a small geometric bronze-and-ivory seal above the hero on successful activation. Keep its center transparent. | Hold a steady mark while protection applies. Contract and fade as it ends. Use position and silhouette to distinguish the seal from the floor ring. | `NS_SupportGuardianSeal` |

## Runtime and editor wiring

1. Define a typed read-only event in the support feature. Include a cue enum, phase or segment index where applicable, `RunId`, `AbilityId`, world-space origin/contact, weak attachment target and game-time expiry or fraction when required. Emit from confirmed ability state and results. For Ida's muzzle accent observe the existing `FGirlSaviorWeaponShotCue` in the feedback presenter and require a read-only query that confirms the currently bound hero has the rate effect. Define end paths for attachments and end-of-run cleanup independently of visual completion callbacks.
2. Extend the existing `AGirlSaviorCombatFeedbackPresenter` and `BP_CombatFeedbackPresenter` with support presentation bindings. Subscribe by the encounter's forwarding API before taking the first snapshot. Use current state to reconstruct persistent barrier, seal, turret and slow visuals if the presenter binds late. Hide presentation during an extraction save modal. Resume persistent visuals from the same gameplay state if the extraction returns to combat. Remove old handles and components on replacement, close, unbind, retirement and `EndPlay`. Guard against events for another run and against duplicate start/refresh for the same owner. If an asset reference is missing, log it once and keep the mechanic and HUD running.
3. Preserve the lightning and turret shot meshes' local +X endpoints from 0 to 100 cm when adjusting the art. The presenter aligns the component with the actual hit and scales X to the segment length. Maintain the weapon arc, ring and seal silhouettes when adjusting their meshes or emissive materials. Barrier depletion uses a separate open-arc system. Combat presenter Blueprint defaults hard-reference the systems and sound for cooking.
4. Use one reusable attachment for each slow target, one barrier and one seal for the hero, and one deployed turret. Lightning is at most three transient strokes per cast and a turret shot is at most one streak. Keep transient tails short. Use no gameplay collision, camera shake, full-screen flash, dynamic light or persistent marks in the aim area for these cues. Niagara quality or missing effects must have no influence on hits or expiry. Verify pause behavior with live effects and use game-time presentation timing for the visual sequence.

## Visual acceptance

- Capture start, peak, fade and cleared frames from the real expedition camera on the representative route. Compare Liora/Ida and Ida/Saira in a mixed fight with a Charger stripe or Shooter warning, the base Torch, an open bag and a busy loot feed.
- Check that players can recognize lightning versus turret projectiles and identify a charged, depleted or refilled barrier and the active seal from their shapes. Repeat with sound muted and reduced saturation. Check for clipped beams at the edge of the frame and that both warnings and an escape corridor remain visible.
- Leave a room mid-turret, kill a slowed enemy, pause during the seal, then finish or die. Check attachment and emitter counts after each cleanup. Use the same route and view to compare the feedback presenter's cost before and after enabling support. Record frame cost and peak component counts with the capture. [Combat readability](../../OpenItems/GS-028-EnemyAttackFeedbackPlaytest.md)
