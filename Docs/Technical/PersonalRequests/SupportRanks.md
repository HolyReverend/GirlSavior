# Step 23 — Permanent support ranks

[Implementation plan](ImplementationPlan.md) · [Support rules](../../GameDesign/Mechanics/Heroines/HeroineSupport.md#постоянные-улучшения-способностей) · [Rank prices](../../GameDesign/Mechanics/Progression/UpgradeResources.md#стоимость-одного-ранга)

## Purchase and persistence

Extend `UGirlSaviorProgressionRules` with six authored offers in `DA_HeroWeaponProgression`, identified by the two new `EGirlSaviorProgressionUpgrade` values `LioraChainLightning` and `LioraStaticTrace` and their prior rank. Reuse `TryCommitProgressionPurchase` and its operation receipt. Add independent rank fields to `FGirlSaviorCampaignProgression` and keep existing hero and weapon identifiers and offer defaults. The old two-offer fixture format remains valid for existing hero and weapon checks.

Ranks I–III require hero level 2, 5 and 10. Charge 8/10/12 Echo Threads, 0/2/4 Resonance Prisms and one Storm Vein for Lightning or one Spark Amber for Static Trace. Validate the displayed price and prior rank, then debit and advance the selected rank in a single campaign write. Reject stale confirmation, missing handover, rank skip or cap. Verify receipt chains and old schema defaults. Shipping loot must supply the support materials and both distinct rare resources through a repeatable, visible earning route.

The optional Resource Gathering final chest adds 4 Echo Threads and 1 Resonance Prism for new runs. Retain its existing weapon materials and the uniform draw from the nine unique resources. The Camp card advertises the support materials. Checkpoint restore recognizes the original and expanded award compositions without rerolling or changing the saved chest.

## Expedition runtime

`UGirlSaviorExpeditionSessionSubsystem` stamps each chosen support slot from the committed campaign and uses the verified saved slot ranks on Continue. Accept Liora ranks 0–III and rank 0 for other implemented heroines. `FGirlSaviorSupportRun` resolves ranks while building its existing runtime slots. Chain Lightning first hit uses 12/13.2/14.4/15.6 damage and jumps deal half. Its existing temporary card multiplies the ranked value. Static Trace uses speed multipliers 0.90/0.87/0.84/0.81 for 1.5 s. Automatic Lightning target selection stays independent of aiming. Static Trace uses a qualifying surviving direct weapon hit.

Populate `SupportRankSum` in the existing expedition selection snapshot from all purchased support ranks. Freeze it with generated layout selection and replay from the recorded budget. Confirm selected and unselected Liora produce the same campaign contribution to new selection.

## Focused checks

- Compare before handover, low level, wrong unique item, just enough materials and cap. Retry the same purchase after a failed or uncertain write. Reopen and verify the rank, exact debit and original receipt.
- Compare rank 0 and I hit damage, half-damage jump, temporary card multiplier and 1.5-second movement effect. Fire a projectile into a surviving target and then miss while automatic Lightning can strike.
- Continue a checkpoint with frozen ranks. Check generated budget immediately before and after purchase. Confirm the rank-0 support and original hero and weapon purchases through existing tests.

## Required skills

- `ue-data-assets-tables` for the offer catalog and repeatable loot source.
- `ue-serialization-savegames` for purchase receipts and frozen resume state.
- `girlsavior-combat-design` and `girlsavior-progression-balance` for exact ability and progression values.
- `ue-testing-debugging` for purchase, damage and budget assertions.
