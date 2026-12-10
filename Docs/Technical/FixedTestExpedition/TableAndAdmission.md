# 27B · Camp card and trusted admission

Define `GirlSavior::FixedTestExpedition::MissionId` and
`IsMission(FName)` in `Expeditions/GirlSaviorFixedTestExpedition.h`.
Keep recognition available for rejecting a reserved checkpoint in every build.
Compile the Data Asset path and discovery into non-Shipping targets.

## Table and lookup

- `UGirlSaviorExpeditionCatalog::FindUniqueExpedition` resolves the reserved
  ID from the dedicated definition in non-Shipping. Require the exact ID and
  validate using `UGirlSaviorCampDefinition::ResolveExpedition` and the
  ordinary mission validation. Shipping rejects the reserved ID. Keep the
  saved catalog's ordinary mission order, asset references and region data.
- In `GirlSaviorCampPlayerController.cpp`, append one test card on the
  starting-region Missions page using the existing card view builder.
  Keep ordinary default mission selection. In the card inspection and
  preparation rules, treat the test as a repeatable authored scenario
  independent of ordinary rescue completion. Use the existing controller and
  widgets. Show starter weapons and no support while preparing the test and
  suppress campaign weapon and support edits on its preparation path. Keep
  the ordinary draft selections available on returning to another card.
- `FGirlSaviorCampPreparation::ValidateForLaunch` provides the normal mission
  and progression references. It omits heroine support and personal requests
  for the reserved card. `RequestLaunch` resolves the trusted definition
  again. Its ordinary campaign ID guard still protects the originating Table
  visit. Derive test equipment and progression from the isolated campaign
  described in [27C](CampaignIsolation.md).

## Admission

- Keep the prepared mission destination work through `CampRunId` and the
  normal claim and commit sequence. The reserved mission always stays authored.
  Its destination comes from the editable definition, so scenario replacement
  can change the world and mission mode using the existing supported binders.
  Keep the card on the starting-region Table even when the replacement uses
  another region. The test route can start before campaign Hunt, region or
  Table II unlocks. A survey still needs a valid neighboring target and its
  authored survey bindings. The test definition may reuse the campaign survey
  pair because the two campaigns never share receipts.
- Guard ordinary checkpoint load and resume against the reserved mission ID.
  The memory-backed test store may write that ID while the matching trusted
  run is active. The initial test map retains its placed managed route, so the
  encounter rejects direct startup without a matching pending launch. Exercise
  missing and arbitrary travel tokens and a checkpoint with the reserved ID
  and an otherwise existing campaign world.

## Required skills

- `ue-cpp-foundations`, `ue-data-assets-tables` and
  `ue-gameplay-framework` for trusted mission resolution and travel.
- `ue-ui-umg-slate` for the existing card and preparation view.
- `test-driven-development` and `ue-testing-debugging` for focused
  admission and ordinary-card regression checks.
