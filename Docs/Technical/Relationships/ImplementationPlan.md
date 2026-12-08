# Step 22 implementation plan — Relationships and scene availability

Deliver Liora's first personal story from a verified rescue through the Campfire introduction, trust, and a choice between close friendship, mutual romance, or postponement. At the Campfire, Stories shows the next action. Near the Expedition Table, Liora offers the same available personal scene alongside repeatable conversation and her existing support information.

Unreal Engine 5.9 Preview, native GirlSavior runtime, Unreal DataTables, UMG and campaign bank saves. Reuse Step 21's reader and a single read-only story resolver for Camp. Commit scene outcomes through the existing story save path and the qualifying objective through the existing expedition settlement.

[Roadmap Step 22](../Roadmap/PlayableBaseline.md#step-22) · [Relationship rules](../../GameDesign/Mechanics/Heroines/HeroineRelationships.md) · [Scene progression](../../GameDesign/Mechanics/VisualNovel/VisualNovelProgression.md) · [Camp interface](../../GameDesign/Mechanics/Camp/RelationshipInterface.md) · [Step 21 acceptance](../VisualNovel/Acceptance.md#player-verdict) · [GS-020](../../OpenItems/GS-020-RelationshipsPlaytest.md)

## Starting point and scope

- The verified rescue roster already opens `C01_M01` at the Campfire, including a return after defeat following evacuation. Its existing v14 completion opens the trust episode in Step 22. Use the same rescue predicate for genuine older saves with Liora on the roster. See the [Step 21 campaign contract](../VisualNovel/CampaignPersistence.md#data-and-ownership).
- Deliver the minimum authored set for one heroine. The plan proposes one repeatable route conversation and one short follow-up episode per chosen branch. Usual meetings are with Liora by the Table, including with Table I and without a shelter. Her discussion of routes and landmarks connects her Camp role to the episode. Table II and Reconnaissance keep their existing rescue and construction prerequisites.
- Step 23 owns the ring request, handover, rank purchases and their extra scene. Shelter scenes follow the separate design conditions tracked in GS-020. Step 24 owns direct main-menu Continue into a visual novel scene. Step 22 uses the existing Camp resume route. Liora's rank-0 support comes from rescue throughout the sequence.

### Step 23 handoff

Use the authored `C02_R02` for handing the ring to Liora near the Expedition Table. The CSV starts at `C02_R02_Hero_D01` and ends at `C02_R02_Liora_D10` with `Exit=Complete`. In Step 23, register and bind it as a once-per-campaign visual novel scene. Offer it after verified extraction puts the ring in Camp storage. On explicit completion, consume one ring, close the request and unlock both rank purchases in one verified write. Check that interruption preserves the ring and that reload or retry cannot consume it twice. [Handover dialogue](../../Narrative/Dialogues/Camp/Camp_RequestTurnIn_Liora_CopperRing.csv) · [Request rules](../../GameDesign/Mechanics/Heroines/SupportRequests.md#от-просьбы-до-улучшения)

## Delivery order

| Pass | Implement | Check before the next dependent pass |
| --- | --- | --- |
| 22A | [Persistent milestones and verified scene exits](ProgressionAndPersistence.md). Introduce the proposed v15 fields, scene rules and typed outcome. Start with genuine v14 data. | v14 opens and preserves the introduction and draft. Focused native tests pass for legal transitions, interrupted writes, exact retries and conflict rejection. |
| 22B | [Qualification via expedition settlement](ExpeditionQualification.md). Land the objective hook against the 22A story fields. | Tests distinguish a pre-trust completed result, a later unfinished objective and a later completed objective with defeat. Qualification publishes with the result once. |
| 22C | [Liora's published dialogue](DialogueContent.md). Prepare the narrative briefs while 22A–B proceed. Bind the real graphs against the proposed protocol after the relevant native handling is ready. | Imported data matches the source. Both branch endings, postponement, repeatable conversation and cold draft restore are playable in the reader with the real DataTables. |
| 22D | [Camp meeting points and Stories](CampIntegration.md). Wire actual Campfire and Table-side interactions, journal and saved scene recovery. | Rendered PIE through the saved map shows the same next action in Stories and at its meeting point. Check mouse and keyboard, Liora's Camp role and the normal support entry. |
| 22E | [Integrated verification and acceptance](Verification.md). Exercise the saved map, native Automation, rendered PIE, isolated Win64 Development and cold restart, then record the player's verdict. | The matrix passes in its specified modes. Record user acceptance before advancing the roadmap baseline and cleaning up local test builds. |

22B and dialogue authoring can proceed independently once scene IDs, typed outcomes and saved field names are fixed in 22A. Keep the approved scenario copy and saved assets together when integrating 22C. Use the project stage workflow when execution starts.

## Integrated acceptance

- [ ] With a new profile, rescue Liora, return to Camp and find the introduction without a shelter. From a v14 profile with the introduction already completed, go directly to the trust episode. Repeat the ordinary topic and check that milestone progress only changes on explicit personal scene completion.
- [ ] Complete an expedition before trust, then complete trust. The old result, a later incomplete route, and repeated Camp visits leave the same journal instruction. Complete a later main objective and return or die after it. After the report closes, both Stories and Liora offer the closeness conversation. Liora can be absent from the support loadout during these runs.
- [ ] Postponement keeps the conversation available across Camp visits and a full restart. Saving halfway through a choice preserves a draft. Complete friendship and mutual romance from separate copies of the same eligible profile and verify the corresponding follow-up, journal entry and rank-0 support after cold reopen.
- [ ] Fault and compatibility controls preserve the exact previous verified state or publish the complete new state once. Check story replacement and recovery, existing Camp purchase and mission flows, active expedition Continue, and pending result precedence.

## Required skills

- `stage-orchestrator` when executing the complete stage. Follow the [project gameplay verification rules](../../../AGENTS.md#unreal-gameplay-verification).
- `game-quest-narrative-architect`, `dialogue-systems` and `visual-novel` for the campaign gates, authored dialogue and Step 21 reader reuse.
- `ue-serialization-savegames` and `save-systems` for v14 compatibility and verified writes.
- `ue-data-assets-tables`, `unreal-engine-skills-for-codex:unreal-mcp` and `ue-ui-umg-slate` for saved assets and Camp entry points.
- `ue-run-tests`, `ue-pie-python`, `ue5-performance-packaging` and `verification-before-completion` for integrated evidence.
