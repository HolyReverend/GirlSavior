# Step 6 · Heroine rescue implementation plan

**Status** — Step 6 complete. The 6D technical matrix and the Win64 Development acceptance archive passed. The user accepted the ordinary-play PIE checks on December 1, 2026. [6D evidence](Acceptance.md#6d-execution-record--2026-11-30) · [User acceptance](Acceptance.md#user-acceptance--2026-12-01)

**Goal** — Deliver Liora’s first playable rescue through the normal Table, using the [rescue state machine](RouteAndState.md) and [verified evacuation](PersistenceAndLoot.md). The [fixed two-branch work](../FixedTwoBranchRescue/ImplementationPlan.md) expands the original Step 6 layout.

**Engine** — Unreal Engine 5.9 Preview, existing `GirlSavior` Runtime module. C++ owns rules and storage commands. Level actors, Data Assets and UMG compose the route and display its state. Use names without `Prototype` for gameplay classes and Blueprints created or renamed in this work. The content package names and legacy test paths in this plan identify existing assets.

## Required skills

Use `stage-orchestrator` for the whole roadmap step and `test-driven-development` for native changes. Use `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python` and `verification-before-completion` for acceptance. Use `unreal-engine-skills-for-codex:unreal-mcp` for live Unreal work and the required skills in each linked document for its work. Add other relevant skills when needed. [Implementation rules](../ImplementationRules.md) · [Unreal skill routing](../../../Codex/UnrealSkills.md)

## Starting point and step boundaries

This table records the pre-Step-6 baseline and the original delivery targets.

| Area | Starting point and target |
| --- | --- |
| Route and combat | `Rescue.Liora` already launches `/Game/Maps/TestMaps/RescueLiora` with placed enemies, a shared interaction point, two returns and a gated forward route. Keep the route playable while making the evacuation gate explicit and making charge and completion states observable. |
| Storage | Campaign schema v3 saves heroine ownership. Add an objective receipt for the exact run in the same verified write. Keep the existing terminal receipt, loss policy, pending result and Camp travel. |
| Presentation | The current route supplies objective text and percent. Add the zone outline, explicit charge bar and seconds, pending-verification feedback, and named rescue result using the current HUD and Camp modal. |
| Rewards | Use the existing bag, feed, cache and settlement for the design’s rescue awards. The amounts in the material and Camp design are starting playtest values. |
| Steps 7 and 17 | Step 7 authors reinforcement profiles, admission and combat pressure. Step 17 persists and restores the active expedition. Test Step 6 with the current placed-enemy route. |
| Later content | The contract supports a different heroine ID and authored room chain. Deliver Liora’s route here. The roadmap schedules the other two routes after the first rescue and relationship line, and the design orders availability Liora → Ida → Saira. |

[Rescue design](../../GameDesign/Mechanics/Expeditions/HeroineRescue.md) · [Expedition types](../../GameDesign/Mechanics/Expeditions/Expeditions.md) · [Current architecture](../Architecture.md) · [Step 7](../ExpeditionCombat/ImplementationPlan.md) · [Step 17](../SaveSystem/GameplayIntegration.md#expedition-checkpoint-capture-in-step-17)

## Delivery order

Start from the current worktree. Read the existing rescue probe and tests before authoring. Record the baseline map, room and door IDs, portal extents, exit placement, saved catalog values and test outcome. Save changes to the ordinary mission asset and map together with their native readers. Use an isolated campaign for every case that changes progression. [Build and recovery workflow](../../../Codex/UnrealMCP.md#build-and-recover)

| Pass | Files and work | Gate for the next pass |
| --- | --- | --- |
| 6A · Route core | `Expeditions/GirlSaviorExpeditionDefinition.*`, `GirlSaviorExpeditionRoute.*`, `GirlSaviorExpeditionInteractionPoint.*`, `Encounters/GirlSaviorCombatEncounter.*`. Add explicit gate and typed phase. Add a native fixture that runs the route through the actual interaction, encounter and damage APIs. [Route and state](RouteAndState.md) | Invalid portal, gate and ID bindings reject launch. Valid retreat and re-entry preserve charge. Damage at the threshold defeats the run before a rescue write. |
| 6B · Commit and reward | `Expeditions/GirlSaviorExpeditionSessionSubsystem.*`, `Save/GirlSaviorCampaignSaveGame.h`, `GirlSaviorCampaignSaveCodec.cpp`, `GirlSaviorCampaignSaveSubsystem.*`, `Expeditions/Loot/` and native terminal resolution in `Encounters/`. [Persistence and loot](PersistenceAndLoot.md) | A verified receipt inserts the roster ID once. Ambiguous readback either adopts that exact award or leaves the objective incomplete. A terminal retry uses one frozen payload. |
| 6C · Saved route and presentation | Existing `RescueLiora`, `DA_Expedition_RescueLiora`, material catalog, Camp, interaction points, combat HUD and Camp result widgets. [Unreal authoring and interface](UnrealAuthoringAndInterface.md) | Fresh Editor readback and the cooked game launch the actual card. The hero can read the charge, retreat, return, evacuate and use either available exit. |
| 6D · Acceptance | Run the matrix below. Extend the existing non-Shipping probe for deterministic regression coverage where useful. Use separate ordinary-play runs for layout and feedback. | Build, Automation, saved-asset readback, rendered PIE and cooked Win64 Development evidence are recorded for the applicable checks. |

## Acceptance matrix

| Case | Run it through | Expected result |
| --- | --- | --- |
| Clean launch | Open the ordinary Table on a new campaign with the default pistol. Select «Спасение Лиоры». Walk into the arena and wait before pressing the mapped interaction key. Hold and press it again after activation. | One activation, zero charge before activation, no Liora in Camp or support slots before rescue, and no final interaction. |
| Cumulative charge | Start, move out of the zone and retreat to the approach room. Return through the same entrance. Pause gameplay during charging. Take nonlethal damage and allow an enemy inside the outline. | Charge persists outside, pauses with simulation, resumes automatically, and reaches the target after about 30 cumulative game seconds inside. The combat actions and attack warnings remain usable. |
| Failure and retry | Early exit at partial charge. On another run die before the threshold and at the threshold frame. Relaunch each time. | The report says the heroine stayed in the Abyss, the card is available, and the new run starts at zero. The bag settles through the usual return policy. |
| Successful final and early returns | On separate fresh campaigns, evacuate while a placed enemy is alive. Use the final exit in one run and backtrack to the early exit in another. Open the construction cache on approach and the final cache after evacuation in the final-exit run. | One evacuation cue, one award batch, open forward door and correct independent exit and objective results. The construction cache and final cache each give their own contents once. Camp shows the completed card, Liora and her support choices. |
| Defeat after evacuation | Die after the objective commit. Repeat with a write that becomes verifiable only during terminal resolution. | Both reports show hero death and Liora’s rescue. Apply `floor(stack / 2)` to each full material stack, including the objective reward. With only the objective batch, keep two threads and two building materials. The single prism and mounting assembly are lost. |
| Faults and identity | Inject failed writes, uncertain readback followed by both possible resolutions, mismatched identity, duplicate command, stale terminal retry and failed Camp travel. | No fresh rescue write after terminal intent. One exact adopted receipt gives one award. The verified unchanged branch permits the applicable retry. Wrong identity cannot change ownership or the warehouse. Travel retries reuse the result. |
| Reload | Restart on a campaign with verified Liora and no terminal receipt, with a pending terminal report, and after acknowledging that report. Load a genuine v3 bank with Liora already owned. | Camp loads the verified roster in all applicable cases. A pending terminal report reopens once with the same data, and acknowledgement survives restart. Step 6 restores Camp from an interrupted active run. v3 ownership and old reports remain readable. |
| Existing routes | Use the Table for Supply Vault, Abandoned Guardroom and the Combat Clear fixture. Launch a weapon route with Liora as support once available. | Weapon and combat gates, bags, return, result acknowledgement and Liora’s authored abilities keep their existing behavior. |

Run the new proposed `GirlSavior.Expeditions.Rescue.Route` fixture and the existing `GirlSavior.Save.Campaign.Rescue`, `GirlSavior.Expeditions.Catalog`, `GirlSavior.Expeditions.WeaponSearch.Route`, `GirlSavior.Expedition.Loot`, `GirlSavior.Camp.ExpeditionSession` and `GirlSavior.Camp.Results.CommittedPresentation` filters. Run the full `GirlSavior.` suite after integration. Record exact filters and counts, including warnings and unfinished tests. Build Win64 Development Editor and cook Win64 Development. Use the existing `-GirlSaviorRescueProbe=Abort|Success|DefeatAfter` for repeatable checks and verify the real Table flow in rendered PIE and a cooked build.

Put fresh logs, reports and captures under `GirlSavior/Saved/HeroineRescue/`. Record build, campaign, map, gear, timings and what was observed. Update [current architecture](../Architecture.md) after verifying runtime changes. Use [GS-014](../../OpenItems/GS-014-RescueTrialPlaytest.md) for rescue acceptance and leave its pressure checks open until the Step 7 playtest. Record relevant save, HUD, loot and results findings on their existing cards. [Open-item index](../../OpenItems/Index.md)

### Manual PIE acceptance

Start PIE from `/Game/Maps/TestMaps/CampPrototype`, open the ordinary Expedition Table and choose «Спасение Лиоры» with the pistol and empty support slots. Use a fresh isolated Editor `-GirlSaviorWeaponTestProfile=<nonzero 32-digit GUID>` for each run that ends in a verified rescue. A failed run can be retried on its original profile. [Save namespace](../SaveSystem/Storage.md#namespace-and-fault-isolation)

1. **Partial charge and retry.** Enter the arena and wait with the portal unstarted. Activate it with the displayed interaction key, hold and press again, and check one uninterrupted charge. Leave the outline through the approach door, pause PIE briefly, return and confirm the same charge resumes. Exit early below 100%. The report says the heroine stayed in the Abyss, and a new attempt starts at zero.
2. **Evacuation and combat readability.** Keep a placed enemy alive. Move, fire, dash and take nonlethal damage while charging. Check the contour and warning shapes under the Torch and the charge text with sound muted. Check 720p and 1080p for legibility. The counter reaches 30 seconds in the zone and pauses outside. On confirmation, the portal opens once, the heroine disappears and the forward door becomes available. The approach cache gives four construction materials separately. The final cache gives one unique material after the rescue.
3. **Results and return.** Use the final exit once. On fresh profiles, use the early exit after evacuation and die after evacuation. In each report, identify the outcome, Liora's portrait and one material's three quantities. On the defeat report, the hero is dead and Liora is safe. Try Tab and Shift+Tab, open and close the pause layer with Esc, then use «В лагерь». Camp movement returns and the rescued heroine can be chosen for weapon expedition support.

Record the cases played and any failed step with its screen resolution and observed result on [GS-014](../../OpenItems/GS-014-RescueTrialPlaytest.md), [GS-024](../../OpenItems/GS-024-ExpeditionHUDPlaytest.md) and [GS-025](../../OpenItems/GS-025-ExpeditionResultsPlaytest.md).
