# Heroine support implementation plan

**Goal** — Launch with zero, one or two different rescued heroines, make all six abilities work at rank 0, and show both abilities in Camp and in the expedition HUD. Give each ability a distinct world cue.

**Architecture** — Camp resolves heroine IDs to a trusted launch payload. The encounter owns the support run and provides the same room, camera and damage boundaries it uses for combat. UMG and Niagara read confirmed state.

**Engine** — Unreal Engine 5.9, existing GirlSavior C++ runtime module, Data Assets, UMG and Niagara. Use the [current project architecture](../Architecture.md) for the installed engine build and existing live entry points.

## Required skills

Use `stage-orchestrator` to execute this whole step, `subagent-driven-development` or `executing-plans` as appropriate to the chosen execution mode, `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python` and `verification-before-completion`. Use the mandatory skills in each linked spec for its work. Add other skills when the work calls for them. Follow the [implementation rules](../ImplementationRules.md), [skill routing](../../../Codex/UnrealSkills.md) and [editor workflow](../../../Codex/UnrealMCP.md).

## Read in implementation order

| Topic | How to use it |
| --- | --- |
| [Architecture](Architecture.md) | Read first for owners, lifecycle and dependencies. |
| [Selection and travel](SelectionAndTravel.md) | Implement slots, rescue gating, campaign test provisions and the launch payload. |
| [Abilities](Abilities.md) | Implement one shared target/damage path and each heroine's effect pair. |
| [Interface](Interface.md) | Wire the Expedition Table, Camp profile and expedition HUD. |
| [Visual effects](VisualEffects.md) | Author the cue assets and bind them to existing feedback presentation. |

Use [shared design](../../GameDesign/Mechanics/Heroines/HeroineSupport.md) and the three heroine files as the gameplay source. For the HUD, Step 5 explicitly adds a visible passive row to each heroine's card. Rescue progression enters through Step 6. Purchased ranks, personal requests and active-run checkpoint storage have their own later roadmap steps. Keep the shipped v2 campaign schema, existing save readers, normal weapon editing, loot and expedition outcomes. Use names without `Prototype` for gameplay classes and Blueprints. Keep historical map fixtures usable.

## Build order

### 1. Optional selection and trusted travel

- [ ] Recheck the workspace, actual engine, editor and cook roots. Capture baseline output for `GirlSavior.Camp`, the weapon route and expedition settlement suites. Read the code seams in [Architecture](Architecture.md#current-seams).
- [ ] Update `CampPreparationTests.cpp`, `CampSupportTests.cpp` and `CampExpeditionSessionTests.cpp` for zero, slot 2 alone, both slots, duplicate, stale ownership, forged entries and commit semantics. Keep launch/recovery tests going through the normal controller, session or encounter entry point.
- [ ] Implement the slots, readiness query and isolated fixture, resolved launch, and hero-asset migration in [Selection and travel](SelectionAndTravel.md). Introduce the three active definition types and references for asset validation in the same saved-content change. Complete their behavior in tasks 2–4. Wire the existing Table controls to the new native draft in this task so the normal launch path already works. Run the changed tests and a clean-profile Table → weapon route → Camp round trip.

### 2. Shared combat seam and Liora

- [ ] Add `Tests/HeroineSupportCombatTests.cpp` cases under `GirlSavior.Support` for target filters, ties, slow refresh, following a lethal first lightning hit, damage attribution and no passive from support damage. They should expose absent active behavior before the implementation. Update `CampCombatEffectTests.cpp` to consume resolved heroine slots.
- [ ] Implement the encounter query, delivery, activation deadlines and typed state changes in [Abilities](Abilities.md#shared-targeting-and-damage). Keep Liora's existing slow and add her lightning. Verify the existing credited ordinary-kill test with a support source and run the focused suite. With one provisioned heroine, launch the ordinary route and confirm both Liora effects in one fight.

### 3. Ida

- [ ] Add focused cases for all three weapon cadences, a deadline already owed, four turret checks, no target at one deadline, a displaced enemy, a frame that crosses deadlines and leaving the room during deployment.
- [ ] Implement Ida's active using the same target and damage seam. Wire cancellation through the existing encounter lifecycle and expose persistent deployed state separately from cooldown. Play one provisioned run with Liora and Ida. Verify both actives and the existing weapon switching behavior.

### 4. Saira and lifecycle

- [ ] Cover threshold equality, barrier-only damage, blocked hits, expiry, lethal hit, consecutive resolutions in one frame, rebind, complete cleanup and pause. Verify with positive physical and magical resistance and a pre-existing baseline barrier in separate cases.
- [ ] Implement Saira's seal and the owner-scoped receiver grant in [Abilities](Abilities.md#saira). Coordinate it with the existing barrier and encounter teardown. Run all focused combat tests and combat/loot regressions. Test each of the three distinct heroine pairs on the ordinary route.

### 5. Interface and feedback

- [ ] Implement the [interface](Interface.md) in the existing Widget Blueprints and native fallbacks. Exercise focus, descriptions, slot replacement and HUD ready/cooldown states before authoring final cues.
- [ ] Implement the [visual effects](VisualEffects.md) and authored presenter defaults. Verify all six abilities in rendered PIE with the real Torch, camera, threat UI and loot. Save screenshots or video frames for ready, effect peak and cleared states.

### 6. Integrate and accept

- [ ] Open saved assets in a fresh editor process. Validate the Camp catalog, all six ability assets, both weapon maps, presenter defaults, required widget bindings and fixture references.
- [ ] Run Win64 Development Editor and game builds and the full automation suite. Cook with the existing map list, including the Camp, both weapon routes and the current Combat Clear trial. Use the normal Table entry point in PIE and the cooked Development game. Run the acceptance matrix and record results in `GirlSavior/Saved/HeroineSupport/` with fresh evidence paths.
- [ ] Update [current architecture](../Architecture.md), the roadmap and the relevant open-item cards from verified behavior. The broader manual and later roadmap checks stay pending until their own evidence is recorded.

## Acceptance matrix

| Check | Expected result |
| --- | --- |
| Clean campaign | With only the default pistol, open the Table, read the rescue hint, launch with both support slots free, and complete the route. No support effect, HUD stack or turret exists. Existing weapon extraction, loot and return results work. |
| One heroine and sparse positions | Provision Liora. Assign her to slot 2 with slot 1 free. Launch, see both Liora abilities, then return and reopen the Table. Slot 2 is remembered in the same campaign. Set up and successfully launch an empty composition to clear it. |
| Two heroines and access | Exercise all three combinations. Replace or remove one card without moving the other. Try duplicates, over-limit and locked or unknown IDs at both validation boundaries. Cancel the Table and simulate failed travel. The last committed draft and selected weapons follow their own rules. A different campaign and a pristine Shipping launch have no fixture grants. |
| Liora | Trigger slow with all three weapons. Charge and enemy projectiles keep their timing. Chain selects the closest visible current-room target, can jump after a lethal hit, and respects LOS, range and camera guards. A support kill counts once towards the route and loot. |
| Ida | Cadence changes by ×1.06 for future deadlines. Four shot opportunities happen on game time, with fresh targets, and the construct is traversable. A missed check does not retry when a target appears. Room transition clears the construct and preserves cooldown. |
| Saira | Show barrier at start, depletion and six-second refill. Threshold activation comes only after a health loss that leaves the hero alive. Existing resistance applies before seal mitigation and barriers. Cooldown expiry alone never reactivates the seal. |
| Pause and end | Pause mid-turret and seal, then resume. Game-time deadlines stay fixed. Test a possession gap, a different pawn, early and final exit, defeat, failed bind and EndPlay. Force extraction save pending with support active. Retry to success and verify cleanup, then repeat with `FailedUnchanged` and verify combat resumes with the same support state. Verify that a run closed inside damage still publishes that result and that no later shot or timer escapes. A second launch starts fresh. |
| Interface and VFX | At 1280 × 720 and 1920 × 1080, demonstrate both abilities in preparation and combat, radial cooldown, waiting and simultaneous active/cooldown states. Check keyboard focus and mouse interaction. Confirm both cards, filled loot feed, bag and enemy warnings stay readable. |
| Existing routes and disk I/O | Both weapon searches still grant the first-time weapon only on extraction and still offer resource replays. The Combat Clear trial, defeat and pending report round trip still settle once. Reopen a previous campaign and confirm its weapon and report data. |

### Commands and evidence

```text
Build.bat GirlSaviorEditor Win64 Development -Project="<absolute path to GirlSavior.uproject>" -WaitMutex
Build.bat GirlSavior Win64 Development -Project="<absolute path to GirlSavior.uproject>" -WaitMutex
Automation RunTests GirlSavior.Support
Automation RunTests GirlSavior.Camp
Automation RunTests GirlSavior.
```

Use the live or editor-closed automation procedure in the [editor workflow](../../../Codex/UnrealMCP.md). For a closed run, export the automation report and log to a fresh folder and verify a nonempty test list with zero failed or unfinished entries. Use the [last settlement procedure](../ExpeditionSettlement/ImplementationPlan.md) and current cook list for the packaged regression. Add a dated execution record with build/automation results, observed PIE and packaged paths, and each manual result or deferred check. Cross-link [GS-018](../../OpenItems/GS-018-HeroineSupportPlaytest.md), [GS-019](../../OpenItems/GS-019-CampInteractionPlaytest.md) and [GS-024](../../OpenItems/GS-024-ExpeditionHUDPlaytest.md).

## Execution record · 2026-11-29

- Camp and the session use the campaign-scoped roster query and sparse slots. The shipped campaign schema remains v2. Legacy passive offer fields still resolve the saved fixture and older probe callers. The authoritative launch contains the sparse heroine IDs and resolved active/passive assets.
- The three active Data Assets are saved with inline native definitions. The saved heroine assets carry both references and the portrait. The existing Widget Blueprints render through the expanded native widgets. The HUD uses a Slate radial cooldown ring. The six world cues use the encounter's existing feedback presenter and batched line rendering. The planned Niagara asset pass, turret-specific audio, and the full warning/loot overlap and performance review are pending.
- Win64 Development Editor built successfully. Unreal Automation completed 64 tests, including five with warnings, with zero failed or unfinished. The new support tests cover deterministic target visibility, immunity, lethal lightning jumps, scheduled turret checks, room cancellation and the seal's threshold and mitigation. [Editor build](../../../GirlSavior/Saved/HeroineSupport/EditorBuild6.log) · [Automation report](../../../GirlSavior/Saved/HeroineSupport/AutomationAcceptance/index.json)
- Three isolated rendered Editor game sessions launched through the Table into Supply Vault. Verified zero support, Liora in slot 2 alone, and Ida/Saira in two slots. The probe observes matching slot counts, Liora's slow and lightning, Ida's fire cadence and turret, and Saira's barrier and seal. The probe positions the hero and supplies controlled damage stimuli. [Zero](../../../GirlSavior/Saved/HeroineSupport/RenderedVerified/Run0.log) · [One](../../../GirlSavior/Saved/HeroineSupport/RenderedVerified/Run1.log) · [Two](../../../GirlSavior/Saved/HeroineSupport/RenderedVerified/Run2.log)
- Rendered PIE repeated the two-heroine check after reimporting square portraits. Compared the captured preparation cards and in-world cues with the 1280 × 720 standalone snapshots. [PIE log](../../../GirlSavior/Saved/HeroineSupport/PIE1920/Run.log) · [Camp screenshot](../../../GirlSavior/Saved/HeroineSupport/PIE1920/2-Camp.png) · [Combat screenshot](../../../GirlSavior/Saved/HeroineSupport/PIE1920/2-Combat.png)
- Cooked Win64 Development passed the same three scenarios. The packaged checks ran at 1280 × 720 and 1920 × 1080. A first package omitted the probe because the Game target excludes the Tests directory. The compiled probe now lives with the other non-Shipping Camp probes and starts after the game world is available. [Build and cook](../../../GirlSavior/Saved/HeroineSupport/PackageFinalAcceptance.log) · [Zero](../../../GirlSavior/Saved/HeroineSupport/PackagedFinal/Run0.log) · [One](../../../GirlSavior/Saved/HeroineSupport/PackagedFinal/Run1.log) · [Two](../../../GirlSavior/Saved/HeroineSupport/PackagedFinal/Run2.log)
- Manual balance, first-visit discoverability and the actual rescue unlock remain in the linked open items.

## Rescue and Niagara follow-up · 2026-11-29

- The normal catalog adds the `Rescue.Liora` mission alongside the shotgun and rifle expeditions. The authored rescue route uses placed combatants, an interactable evacuation zone, cumulative charge, an early exit and a gated final exit. Camp hides the unrescued heroine actors and their attached figures and labels together. The rescue query reads campaign schema v3. A verified evacuation remains committed after defeat, and a pending evacuation write is reconciled by readback before the report records the objective. The dedicated reinforcement profiles stay in the broader rescue playtest.
- The rescue probe used the normal Table with a fresh local campaign for each scenario. The three cooked runs returned early, survived after successful evacuation, and died after successful evacuation respectively. The two completed rescues made Liora visible in Camp and selectable in slot 2. Early exit kept the heroine and her card unavailable. [Table](../../../GirlSavior/Saved/HeroineSupport/Niagara/Packaged/Success/RescueTable.png) · [Portal](../../../GirlSavior/Saved/HeroineSupport/Niagara/Packaged/Success/RescuePortal.png) · [Liora available](../../../GirlSavior/Saved/HeroineSupport/Niagara/Packaged/Success/RescueReturnSupport.png)
- Eight saved Niagara systems cover six abilities, a separate turret-shot tracer and the depleted-barrier state. A short spatial turret discharge uses the existing combat attenuation. Lightweight mesh emitters supply the shapes. Narrow world-depth contours maintain contrast against the base Torch. Two rendered stress scenes kept five loot rows and at least two warnings on screen. The short effects were repeated with controlled cue events for capture. Runtime logs show active emitters, particles and recent rendering for the overlapping effects. [Liora](../../../GirlSavior/Saved/HeroineSupport/Niagara/FinalPlay/Stress1/1-Combat.png) · [Ida and Saira](../../../GirlSavior/Saved/HeroineSupport/Niagara/FinalPlay/Stress2/2-Combat.png)
- Unreal Automation completed 65 tests with five warnings, zero failed and zero unfinished. The rescue regression includes unavailable readback, subsequent adoption of the evacuation write and a consistent defeat report. [Automation report](../../../GirlSavior/Saved/HeroineSupport/Niagara/AutomationAccepted/index.json)

- The final Win64 build and cook succeeded. A fresh process loaded the successful isolated rescue profile, assigned Liora at the Table and played both skills on Supply Vault without heroine provision flags. [Package log](../../../GirlSavior/Saved/HeroineSupport/Niagara/PackageFinal.log) · [Restart](../../../GirlSavior/Saved/HeroineSupport/Niagara/FinalPlay/Restart/Run.log)
