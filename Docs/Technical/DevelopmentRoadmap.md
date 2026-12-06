# Technical development roadmap

Updated 2026-12-06. Steps 1–18 form the playable baseline. Expedition checkpoints and repeatable Resource Gathering have passed player acceptance. Camp construction is next at step 19. [Step 17 player acceptance](ExpeditionCheckpoints/Acceptance.md#player-acceptance) · [Step 18 player acceptance](ResourceGathering/Acceptance.md#manual-player-acceptance) · [Mechanics status](../GameDesign/MechanicsChecklist.md)

| Scope | Roadmap section |
| --- | --- |
| Steps 1–18, accepted scope and regressions | [Playable baseline](Roadmap/PlayableBaseline.md) |
| Steps 19–20, Camp construction and regions | [Progress between expeditions](#c-progress-between-expeditions) |
| Steps 21–27, Liora’s story, menus and environments | [Heroine stories and an integrated first session](Roadmap/FirstSession.md) |
| Steps 28–31, traps, altars, audio, graphics and later heroines | [Further mechanics and production](Roadmap/FurtherProduction.md) |

## Blender asset integration

Review the [Blender asset register](../../Assets/Blender/AssetRegister.md) whenever creating or updating this roadmap. Add an asset-specific integration task only for a revision marked **Готов к интеграции** that still needs integration. Link its exact source revision and schedule it under the step that will use it. If that revision is already scheduled, update its existing task. If the planned revision returns to **В процессе**, remove it from scheduled integration until it is ready again. Completed integration remains in the historical record. Steps may still describe asset production and general pipeline work.

## C. Progress between expeditions

Steps 16–18 are in the [playable baseline](Roadmap/PlayableBaseline.md#c-progress-between-expeditions).

| Step | System and increment | Playable check |
| --- | --- | --- |
| 19 | **Camp construction. Next.** Use the saved rescue fact, repeatable Resource Gathering and Camp warehouse for the first choice between Expedition Table II and Living Shelter I. Show the cost, missing material and immediate benefit on the Table. Apply the warehouse debit and building level together, then acknowledge the purchase in the UI and the relevant place in Camp. | Fund both purchase orders through the saved Table. Compare early and completed Gathering using the actual post-rescue balance, then use the zero-balance control in the design. Reopen after restart and check the same building level, debit and next action. Exercise insufficient funds and repeated confirmation. Confirm Table II supplies the unlock condition for step 20. [First purchases](../GameDesign/Mechanics/Camp/ShelterDevelopment.md#первый-выбор) · [Step 18 reward evidence](ResourceGathering/Acceptance.md#18c-execution-record) · [Camp economy check](../OpenItems/GS-007-ShelterEconomy.md) |
| 20 | **Regions and Reconnaissance.** Unlock one Reconnaissance mission with Table II. Put two distinguishable landmarks on the main path with a readable approach and a way to retreat. After the second landmark, carry the map as a separate objective item and show extraction as the next action. Open the region's cards after verified extraction. | Check the first landmark's local response and the 1/2 objective state, walk back to the early exit before the second, and read the map objective at 2/2. Lose the map on one attempt and repeat the mission. Extract on the next and verify the region's card after restart. [Mission and region rules](../GameDesign/Mechanics/Expeditions/Expeditions.md#типы-вылазок) |

**Playtest milestone.** Follow consecutive runs on one new profile from the Table through a rescue, a repeatable earning route and a first purchase. Continue through Reconnaissance once Table II is available. Observe the first attempt without coaching and compare a familiar repeat. Record the time and decisions at each beat, what reached the warehouse, the next affordable purchase and how the player recovered from an early return or defeat. [First playable loop](../GameDesign/FirstSession.md) · [Expedition pacing](../OpenItems/GS-006-ExpeditionPacing.md)
