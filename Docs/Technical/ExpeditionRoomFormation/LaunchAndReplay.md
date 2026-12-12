# Departure, binding and Continue

| Table definition and shell stem | Mission behavior to preserve |
| --- | --- |
| `ResourceGathering`, `ResourceGatheringBorderland` | Two routes to the shared cache. Early and shared cache identities, optional starting-region Ring at convergence, claim opens the independent final gate. |
| `SupplyVault`, `AbandonedGuardroom` before ownership | Protected start, one-enemy introduction, early exit, existing required encounter and gate, the card's weapon pickup, final supplies and exit. |
| Same two shells after ownership | Generated resource replay with the same required clear, hidden weapon pickup, resource settlement and repeat eligibility. |
| `HuntStonebreaker` | Committed Liora prerequisite, single marked target, same supply and final caches, separate target gate. The existing optional Capricious Door variant controls only its own gate. |
| `ReconnaissanceBorderland` | Table II unlock requirements, early exit, ordered landmark sources, final gate opens on the second survey commit. Map delivery and region unlock stay transactional. |

Definitions live under `/Game/Data/DataAssets/Expeditions/DA_Expedition_<stem>`. Shells are `/Game/Maps/TestMaps/<stem>Generated`. Keep the original authored maps and the existing mission-specific fallback checks. Resolve the appropriate catalog path by mission at the existing allowlist in `GirlSaviorGeneratedExpeditionLaunch.cpp`. Extend the narrow Hunt blocker permission for its new catalog. Allow the same catalog on either weapon mode only through the existing canonical mission and replay validation.

## Native rules and asset wiring

- In `GirlSaviorExpeditionAssemblyGraph`, validate physical counts and the projected core/path/seams before considering a departure. Give each new expanded shape one explicit checkpoint slot. Permit it only on an inert shared connection between legal approach rooms. Require visit-only on the other inserted rooms and preserve the implicit Liora checkpoint rule for existing saves. Use the existing entry-marker binding and checkpoint scheduling.
- Validate objective order and gate semantics on the unchanged core roles, with physical reachability checked on the actual graph. Gathering must find the real merge by reconvergence and assess semantic branch roles with inserted rooms excluded. Reconnaissance's legacy graph validation reads the dormant core and its late gate checks use the actual path. Resolve the actual admitted catalog when binding the two landmarks in the shell. Keep weapon lesson adjacency and Hunt's accepted final sequence of optional blocker, quiet approach, target and exit on protected fits. Validate combat capacity against the selected wave and active openings. Empty small rooms introduce no waves or reward sources.
- Add a reflected route reference for the new saved catalog alongside the existing references. `GirlSaviorExpeditionRoute` binds by the admitted catalog identity before materialization. The definition's generation policy selects the new catalog for fresh departures. The materializer owns the spawned rooms and links and uses existing rollback on failed binding. Its mission bindings resolve actual slot IDs and source identities. Extend eligibility where a validated compact room can host the existing interaction.
- Record physical rooms, the used sides, layout source bindings, catalog, revision, budget and route identity in the existing checkpoint payload. The current 32-room limit is sufficient. Continue uses the record catalog, opens the same shell and checks exact replay before restoring combat, gate, loot, objective and entry state. Keep previous references and accepted comparison routes reachable. Verify that changing the active launch policy affects only new departures.
- Keep preflight and fallback behavior. After bounded assembly failure, the verified authored fallback of the selected card runs with its existing checkpoint form. If verification of that fallback fails, keep the same prep draft and campaign banks. A return, defeat or aborted preparation must leave the session ready for a later valid departure.

## Required skills

Use `ue-cpp-foundations` for reflected records and ownership, `ue-serialization-savegames` for old and current Continue, `girlsavior-expedition-world-assembly` for materialization and cleanup, and `girlsavior-expedition-content-validation` for activation and fallback checks.
