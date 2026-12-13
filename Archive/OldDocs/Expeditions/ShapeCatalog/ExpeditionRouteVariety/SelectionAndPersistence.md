# Step 33 · Selection and persistence

> Historical step record. [Current Table generator](../../../../../Docs/GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md)

## Geometry comparison

Use the resolved layout's actual connection edges and placed centers. Walk from the start to the final slot along every complete path. Ignore pocket dead ends and sort the geometry of the complete paths before comparing whole routes, so risk and quiet labels have no effect. Translate the start to the origin and rotate the first passage to the reference direction. Keep ordered centers and seam directions as the comparison evidence. Build early evidence from the first passages and the exit direction of room 3, or the end of a shorter valid path. Compare actual routes even when the shape IDs, regions within the layout, variant IDs or seeds differ. Use mission/card ID plus campaign region for the history key.

## Bounded choice

In `TryBuildExpeditionLayout`, keep the current deterministic attempt order, maximum eight attempts and maximum 256 placements per attempt. A prepared candidate must still pass existing resolved record, entry, mission and puzzle checks. Launch-specific preflight should operate on a copy of the trusted launch. Use the first admitted route with a different course and early opening, then the first admitted route with a different course, then the first admitted repeat. A fresh save uses the normal first admitted route. A repeat is a successful generated departure and has its own diagnostic. When no candidate passes, use the existing verified same-card fallback or return the player's choices to preparation.

## Atomic history

Read the preference from the verified campaign when the Session Subsystem prepares the new Table departure. Add an optional campaign schema field that stores one latest geometry per mission and region. Bound and validate the representation, preserve it across unrelated writes and migrate old saves with empty preferences. Store the preference alongside the admitted route's initial checkpoint inside the existing verified campaign bank write. A subsequent checkpoint, authored lesson, authored fallback, Development layout replay, Continue, launch rejection or failed bank write leaves the previous geometry intact. Do not copy active checkpoint room or encounter state into the history.

Use the normal resume route, which resolves the saved catalog, shape, room IDs and variants directly. Retain the catalog rows, payloads and profiles old records need. Capture seed, type and catalog revision, shape and selected variants, previous/result geometry, attempts, rejection and replay identities in diagnostics. [Launch and replay](../ExpeditionRoomSelection/LaunchAndReplay.md) · [Commit lessons](../../../../../Docs/Technical/Lessons/CampaignStorage.md#preserving-the-commit-boundary-during-failures)

## Required skills

- `ue-procedural-generation` for deterministic bounded choice.
- `ue-serialization-savegames` for campaign history and compatibility.
- `ue-testing-debugging` and `ue-run-tests` for selection and transaction coverage.
