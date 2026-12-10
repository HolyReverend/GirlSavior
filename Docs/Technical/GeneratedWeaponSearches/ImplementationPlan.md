# Step 30 · Generated weapon searches implementation plan

**Goal** — Generate first-time shotgun and assault rifle searches from the ordinary Expedition Table and preserve each card's weapon, teaching, extraction and replay rules.

**Architecture** — The trusted session chooses a card-specific assembly catalog for a new search and keeps the existing authored destination for a resource replay. The catalog plans the linear route. The shell's placed combat and interaction payloads move into the resolved rooms before the existing route binds them. The active checkpoint retains the resolved layout and live progress.

**Stack** — GirlSavior Runtime C++, UE 5.9 Preview, saved Data Assets and maps, Unreal Python and Automation, Win64 Development.

[Roadmap](../Roadmap/ExpeditionGeneration.md) · [Weapon route and reward](../WeaponExpeditions/RouteAndReward.md) · [Repeat-run contract](../ExpeditionLoot/RepeatRuns.md) · [Room selection](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomSelection.md) · [Execution evidence](Execution.md)

## Constraints

- Start from `491e3f1` plus the current documentation changes. Preserve unrelated work. Keep both fixed maps available at their original package paths for fallback, previously saved runs and Gathering after weapon unlock.
- Keep both weapon searches wave-free. Reserve the existing bypassable introduction, the required encounter and its forward gate, a separate `WeaponFind` room and the final chest and extraction in `FinalExit`. Preserve the Supply Vault optional hearth if present in the authored route.
- Use one catalog per card. Step 30 retains authored Gathering on both acquired cards and leaves the broader route variety for Step 33. Use the existing campaign conditions and existing checkpoint schema.
- Reuse existing room modules, weapons, loot and HUD. No Blender handoff is needed for these graybox routes. [Asset register](../../../Assets/Blender/AssetRegister.md)

## Delivery order

1. [Launch, admission and checkpoint](LaunchAndCheckpoint.md). Add focused coverage for card identity, required-room topology, fallback and resume. Implement spec preparation, Table policy selection and restoring the same generated layout. Gate: focused Automation proves a cross-card catalog cannot substitute the reward or the route.
2. [Room assembly and content](RoomsAndContent.md). Assemble the linear shell, relocate the saved payload, and bind it to the existing weapon route. Author and independently reopen each still-authored card's shell and catalog. Gate: placement checks and ordinary departure through each catalog while policy can still be rolled back.
3. [Verification and rollout](Verification.md). Activate and read back shotgun policy, then rifle. Verify independent pre-unlock, retry, unlock, cold Continue and resource-replay scenarios in rendered PIE and Win64 Development. Recheck previous authored checkpoints and shared generation. Gate: each card has its own technical evidence and player verdict.

## Review focus

- Swapped cards, rewards, encounter groups or authored fallbacks fail admission before settlement.
- A required enemy removed without a confirmed kill cannot open the gate. The approach and early return remain reachable with the gate closed.
- A pickup records one carried weapon and keeps it locked in Camp until extraction. A failed or duplicate checkpoint write cannot mint a second find.
- Continue uses the recorded run and geometry even after the policy changes. Earlier authored checkpoints still use the authored map.
- An owned weapon starts ordinary authored Gathering with a fresh chest and the weapon pickup unavailable. Save and settlement keep their existing resource replay semantics.

## Required skills

- `stage-orchestrator`, `writing-plans`, `executing-plans` and `verification-before-completion` for delivery and evidence.
- `girlsavior-expedition-world-assembly`, `girlsavior-expedition-content-validation` and `ue-data-assets-tables` for route and saved assets.
- `ue-gameplay-framework`, `ue-serialization-savegames`, `ue-testing-debugging`, `ue-run-tests` and `ue-pie-python` for the integrated campaign path.
