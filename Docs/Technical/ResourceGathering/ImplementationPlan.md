# Resource Gathering implementation plan

> This plan records the standalone Gathering mission used in the existing build. Resource Gathering in the current design is the repeatable objective on the Weapon Search path after all weapons are found. [Current design](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md).

**Goal** — Deliver roadmap Step 18 through the normal Expedition Table. The player can take supplies and leave early, follow either branch to the second marked cache, earn the posted objective reward and extract through the final exit. A later departure starts a fresh run.

**Architecture** — The mission definition supplies the two target IDs, the material profile and the posted awards. The saved route binds the caches, exits and shared gate. The existing loot owner supplies the bag and cache claims, the encounter coordinates objective completion with the checkpoint, and existing campaign settlement moves the extracted bag to the warehouse.

**Engine** — GirlSavior on Unreal Engine 5.9 Preview, native gameplay C++, saved Blueprint actors and Data Assets, Win64 Development acceptance. [Project architecture](../Architecture.md)

**Design** — [Roadmap Step 18](../Roadmap/PlayableBaseline.md#c-progress-between-expeditions) · [Mission rules](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md) · [Route shape](../../GameDesign/Mechanics/Expeditions/ExpeditionRouteVision.md#что-меняется-по-типу-вылазки) · [Cache and objective loot](../../GameDesign/Mechanics/Progression/UpgradeLoot.md#сундуки-и-награды-за-цели) · [Construction rewards](../../GameDesign/Mechanics/Camp/ShelterDevelopment.md#строительные-ресурсы)

## Scope and planning decisions

- Start with one authored two-branch route and the weapon material profile. Author the shared route as a reusable mission shape with named placements. The reward contract also covers the support profile in native fixtures. Step 20 adds the separate authored Borderland card. Step 29 takes both Gathering cards into standard generation. [Current assembly and travel](../Architecture/CampaignAndExpeditions.md#route-shape-and-downstream-state) · [Generation rollout](../Roadmap/ExpeditionGeneration.md)
- Opening the early target makes the shared target available. Give the player a return cue if they reach the shared target first. The early extraction point is usable before either claim and stays usable after completion. The final cache is optional and its claim is separate from objective completion.
- The first target combines supplies and the construction cache. The posted completion reward uses the design quantities in [Mission and rewards](MissionAndRewards.md#reward-contract). Use the existing mission XP rule and treat income and pacing as playtest measurements. The worked loot example omits the final cache's ordinary and special contents. [Economy and pacing follow-up](../../OpenItems/GS-016-HeroProgressionPlaytest.md)
- Step 17 supplies checkpoint capture, Continue and terminal settlement. Step 19 consumes the construction stock, Step 20 adds Reconnaissance and Step 23 adds personal request selection. Use the existing Table, HUD, bag, results and graybox room assets for Step 18. [Roadmap](../DevelopmentRoadmap.md) · [Step 17 acceptance](../ExpeditionCheckpoints/Acceptance.md)

## Delivery order

| Pass | Deliverable | Gate for dependent work |
| --- | --- | --- |
| 18A | [Mission, rewards and state transitions](MissionAndRewards.md) | Native fixtures admit a repeatable mission for a fresh starter profile, show profile-correct awards, and prove that the two unique claims alone complete the objective. |
| 18B | [Saved route, Table wiring and player feedback](RouteAndPresentation.md) | Cold Editor readback resolves the saved card and map, both branches provide a usable path to the shared cache and back to the early exit, and the closed shared gate stops traversal. |
| 18C | [Checkpoint, terminal receipt and Continue](Persistence.md) | Focused Automation covers coherent claims, restart before and after the goal, fault and retry cases, and genuine Step 17 save input. |
| 18D | [Integrated verification and acceptance](Acceptance.md) | The normal Table flow passes the Automation, rendered PIE and Win64 Development checks. The user records manual acceptance after the named playthroughs. |

18A–C are implemented. The 18D technical and manual checks passed, and the player accepted Step 18 into the playable baseline. [Technical checks](Acceptance.md#18d-execution-record) · [Player acceptance](Acceptance.md#manual-player-acceptance)

## Integrated acceptance

- On a fresh campaign, start Resource Gathering through Camp with the pistol and empty support slots. Open the first cache and use early extraction. Results show `1/2` and incomplete, with the early supplies and construction stock banked once and zero objective XP.
- From that same Camp, launch again. Both branches reach the same second cache and support retreat. Open both target caches and verify one objective award, one objective XP award and one opened shared gate. Claim the optional final cache and use the final exit. After restart the same verified report and warehouse totals are available, and a third launch starts at `0/2`.
- Continue from committed snapshots before and after objective completion. Cache states, saved random reward, bag, XP and gate agree with the resumed generation. Repeat interaction, two claims on one target, a death during the completion update and failed or uncertain writes preserve the outcome defined in [Persistence](Persistence.md).
- The build still admits the established Weapon Search, its post-weapon resource replay, Hunt and Liora routes with their own objectives. The [acceptance matrix](Acceptance.md) defines the evidence and separation of controlled and live cases.

## Required skills

- `ue-cpp-foundations` and `ue-data-assets-tables` for the reflected mission contract and authored reward data.
- `girlsavior-expedition-world-assembly`, `girlsavior-expedition-content-validation` and `level-design` for the route, saved references and traversal.
- `ue-serialization-savegames` for checkpoint and settlement compatibility. `ue-testing-debugging`, `ue-run-tests` and `ue-pie-python` for native and playable verification.
- Use `stage-orchestrator` when executing the complete stage. Assign stable end-to-end verification to `unreal-qa` under the [project instructions](../../../AGENTS.md#unreal-gameplay-verification).
