# Step 23 — Camp surfaces and authored scenes

[Implementation plan](ImplementationPlan.md) · [Visual novel authoring](../VisualNovel/DialogueContent.md) · [Relationship meeting flow](../Relationships/CampIntegration.md)

## Player actions

At Liora's existing Table meeting, provide a dedicated request action alongside the normal relationship and route offers. After acceptance, Stories shows the next concrete step and Table preparation exposes the opt-in search on Resource Gathering. After a successful extraction, the Table meeting offers handover. Once handover is complete, the Campfire shows both ability ranks, the next effect preview, required level, exact price and missing materials. Keep the Table's support roster and saved launch preview in sync. Preserve the existing journal, navigation, focus and explicit purchase confirmation.

Show the search choice explicitly before launch. The Gathering results point to the next action after delivery, loss, or a return while the request still needs the ring. At Liora's meeting, show the ring in the warehouse when handover is available. The final reader action names the transfer and explains the warehouse debit. Show the confirmation and the two unlocked upgrades in Topics after the verified write.

Derive the extra scene from handover completion, either purchased rank and mutual romance. On the undecided branch, Stories shows the missing relationship condition after the first purchase. Friendship keeps the handover conversation and access to both tracks. The extra event opens through a manual dialogue action.

## Asset and scene contract

Register all three as `OncePerCampaign` visual novel scenes with Liora at `ExpeditionTable`. Keep the existing Camp background, portraits and `DA_VisualNovelCatalog` reference. Author and import the following UTF-8 CSVs using existing dialogue row types. Preserve the handover entry and existing line IDs. Acceptance and handover have an explicit positive choice with a terminal `Complete`, and a separate defer path ending in `Defer`. Only the committed positive path changes the campaign.

| Scene | Entry | Source |
| --- | --- | --- |
| `C02_R01` | `C02_R01_Liora_D01` | `Docs/Narrative/Dialogues/Camp/Camp_RequestAccept_Liora_CopperRing.csv` |
| `C02_R02` | `C02_R02_Hero_D01` | `Docs/Narrative/Dialogues/Camp/Camp_RequestTurnIn_Liora_CopperRing.csv` |
| `C02_S05` | `C02_S05_Liora_D01` | `Docs/Narrative/Dialogues/Camp/Camp_PostRescue_Liora_Conductor.csv` |

Reimport `/Game/Data/DataTables/Story/DT_DialogueScenes`. Import `DT_Dialogue_C02_R01`, `DT_Dialogue_C02_R02` and `DT_Dialogue_C02_S05` in the same folder and save their ID bindings in the catalog.

## Required skills

- `dialogue-systems`, `visual-novel` and `game-quest-narrative-architect` for the scenes and their conditions.
- `ue-ui-umg-slate`, `gamedev-ux-designer` and `gamedev-accessibility-specialist` for existing Camp panels, focus and long Russian labels.
- `unreal-engine-skills-for-codex:unreal-mcp` and `ue-data-assets-tables` for Editor authoring and saved content checks.
