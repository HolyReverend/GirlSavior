# Step 23 implementation plan — Liora's request and support ranks

The player can accept Liora's request after the introduction, find and extract her copper ring, hand it over, and buy separate permanent ranks for Chain Lightning and Static Trace. The first purchase and mutual romance unlock one optional scene in either order. The playable scope is Liora on Unreal Engine 5.9 Preview, in the existing GirlSavior runtime module.

[Accepted roadmap step 23](../Roadmap/PlayableBaseline.md#step-23) · [Request rules](../../GameDesign/Mechanics/Heroines/SupportRequests.md) · [Narrative consequence checks](../../GameDesign/Mechanics/VisualNovel/VisualNovelProgression.md#как-проверить-обещанное-последствие) · [Rank costs](../../GameDesign/Mechanics/Progression/UpgradeResources.md#стоимость-одного-ранга)

## Architecture

Scene completions own request acceptance and handover. The campaign bank owns the warehouse count and confirmed rank purchases. The Table freezes the selected request and support ranks into a managed launch. The fixed Resource Gathering route supplies the ring as a separate interaction after the early return point. Checkpoint and terminal settlement reuse the existing bag, verified campaign write and result presentation.

The story journal and Camp panels project those same campaign facts. Reuse the saved visual novel catalog, DataTable assets and Camp controllers. Continue reconstructs the admitted run from its checkpoint. Step 24 owns new menus and direct visual novel Continue. Ida and Saira retain rank 0 in this step.

## Delivery order

| Pass | Work | Gate |
| --- | --- | --- |
| 23A | [Expedition and campaign](ExpeditionAndCampaign.md#request-and-run-contract) adds the run proof, pickup, settlement and atomic handover | A selected run has one recoverable ring. Defeat loses it, extraction banks it and interrupted handover keeps it. |
| 23B | [Support ranks and difficulty](SupportRanks.md) wires the purchases, launch ranks, effects and generation budget | Each spend is independent and survives restart. The next run uses its frozen values. |
| 23C | [Camp and dialogue](CampAndDialogue.md) integrates the authored scenes, Stories, Table and Campfire. Work can start against the contracts in 23A–B. | Players can reach every action through the ordinary Camp interactions with visible requirements. |
| 23D | [Verification](Verification.md) checks the saved assets, Editor, Win64 and player acceptance | Record fresh technical evidence and the player's verdict before moving the roadmap step. |

## Scenario checks

- Compare an early retreat before pickup, defeat after pickup, extraction with and without the main objective, cold reload, interrupted handover and confirmed handover. Confirm one completion and one ring consumed after retry.
- At the Campfire, verify the level, exact materials and separate purchases for both abilities. Reopen the campaign and inspect the same ranks and warehouse counts.
- At the Table, confirm the ranks. With Liora selected in a new expedition, compare a direct hit on a surviving target and a miss while automatic Lightning triggers. Check the rank contribution to a generated expedition's budget.
- Verify the extra scene after the first purchase and mutual romance in both orders. Verify friendship retains both upgrade tracks and that the extra scene completes once.

The [verification record](Verification.md#player-verdict) separates the accepted follow-up from the broader playtest matrix.

## Execution record

Baseline `4fbd63f`. The workspace already has untracked archive and Blender work. The user authorized plan preparation followed immediately by implementation. The primary owns campaign save and progression, integration and acceptance. Bounded assignments cover route and support runtime and the designated profiles own narrative and player-facing UI work. Build and live editor work use a single owner at a time.

The player accepted Step 23 on 2026-12-08. See the [execution results](Verification.md#execution-results) and [player verdict](Verification.md#player-verdict).

## Required skills

- `stage-orchestrator` and `writing-plans` for ownership, delivery and the plan package.
- `ue-serialization-savegames` for campaign consistency and checkpoint compatibility.
- `dialogue-systems` and `game-quest-narrative-architect` for committed scene consequences.
- `ue-run-tests`, `ue-pie-python` and `verification-before-completion` for technical acceptance.
