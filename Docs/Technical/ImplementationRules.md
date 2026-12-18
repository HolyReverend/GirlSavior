# Technical implementation rules

When changing expedition admission, checkpoint ownership, settlement or Continue for the live same-world flow, follow [Seamless expedition transitions](SeamlessExpeditions/ImplementationPlan.md). Use the current architecture and dated feature records to verify the existing code and fixtures.

Use these rules when planning or carrying out work on Unreal code, assets, configuration, builds, tests, or the editor.

> **Testing on the owner's PC.** This machine has a history of intermittent GPU driver resets (TDR) in other games. If a packaged run crashes, save the logs and repeat the same scenario on the unchanged build. A single reset or access violation (`0xC0000005`) alone cannot establish the cause. Report both attempts and investigate reproducible failures.

Open the [technical planning guide](../../Codex/TechnicalPlanning.md) only when the task includes writing or revising a technical plan. When implementing an existing plan, start with its `ImplementationPlan.md` and follow the links for the assigned work.

## Project approach

- Use the engine version recorded in the current architecture. The task-specific guides below define C++/Blueprint responsibilities and data authoring.
- Use the affected [architecture](Architecture.md) section and consult the [Unreal lookup](../../Codex/UnrealSkills.md) as needed. Use already loaded context when a skill asks for it. Open only the relevant stage sections or guides. A prerequisite link does not require reading or replaying completed stages.

| Work | Read when needed |
| --- | --- |
| C++ implementation, refactoring, code review, or Blueprint integration | [C++ and Blueprints](../../Codex/Cpp.md) |
| Gameplay data, tuning, or content variants | [Data-driven design](../../Codex/DataDriven.md) |
| New folders, files, or assets inside `GirlSavior/`, or naming gameplay classes and Blueprints | [Project layout and naming](../../Codex/ProjectLayout.md) |

## Architecture maintenance

Update [Architecture.md](Architecture.md) or its topic page when responsibilities, wiring, configuration or integration contracts change. When replacing a player entry point, check active skills and test helpers for the old route. Label historical fixtures and verify the current player path against the saved map and runtime evidence. Describe the verified current implementation and keep it concise. Edit the file when its contents need to change.

## Lessons from previous work

Before implementing, auditing, or refactoring, read the lessons that apply to the affected systems. When you document a reusable recommendation, add or update the link to its owning section here.

- Navigation window and staged enemies. [Long same-world visits](Lessons/FixturesAndEvidence.md#long-same-world-visits)
- Passage clearance, occlusion and timing. [Check both closing directions](Lessons/PresentationAndSelection.md#occlusion-during-a-passage)
- Campaign saves and history. [Mixed quest and weapon finds](Lessons/CampaignStorage.md#multiple-finds-in-one-bag) · [Playable test profiles](Lessons/CampaignStorage.md#playable-test-profiles) · [Frozen route signatures](Lessons/CampaignStorage.md#frozen-route-signatures) · [Work during active play](Lessons/CampaignStorage.md#moving-work-out-of-active-play) · [History growth and disk cost](Lessons/CampaignStorage.md#planning-for-history-growth-and-disk-cost) · [Commit failures and retries](Lessons/CampaignStorage.md#preserving-the-commit-boundary-during-failures) · [Reattaching multiple entrances](Lessons/CampaignStorage.md#reattaching-multiple-entrances)
- C++ ownership, reflected identities, stable save keys when embedding assets and cooking native asset references. [C++ and saved assets](Lessons/CodeAndSavedAssets.md#moving-c-ownership-while-preserving-saved-assets)
- Test data and verification. [Fixtures and test results](Lessons/FixturesAndEvidence.md#choosing-fixtures-and-reading-test-results)
- Procedural meshes. [Sloping bevels, triangle normals and sliding faces](Lessons/PresentationAndSelection.md#procedural-stone-bevels) · [Hinges and capture readiness](Lessons/PresentationAndSelection.md#hinged-props) · [Foreground probes and shadows](Lessons/PresentationAndSelection.md#instanced-visuals-and-state-replacement)
- Progression formulas and room variants. [Discrete thresholds and room eligibility](Lessons/PresentationAndSelection.md#discrete-thresholds-and-room-eligibility) · [Retiring a generator](Lessons/PresentationAndSelection.md#retiring-a-generator) · [Historical route comparison across grid revisions](../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/LayoutAndValidation.md#fitting-and-validation)
- Optional request presentation. [Visible state across preparation, pickup, settlement and handover](Lessons/PresentationAndSelection.md#optional-objective-feedback)

## Comments

- Follow the [naming and self-documenting code rule](../../AGENTS.md#unambiguous-naming-and-self-documenting-code). Write C++ comments in clear, simple English and keep them consistent with the implementation.
- For every parameter of a new Data Asset, write a Russian comment explaining what the parameter controls and how it affects behavior. Cover nested parameters as well. Put the comment on the corresponding C++ property or in the Blueprint variable description, depending on where the parameter is defined. These parameter comments use Russian even when the Data Asset class is written in C++.

## Verification

Preserve explicit acceptance checks and applicable [lessons](#lessons-from-previous-work). Combine affected rows. During iteration rerun changed behavior. Recheck broader coverage on a stable integrated revision or when impact is uncertain.

| Risk | Evidence |
| --- | --- |
| Text or tooling | Check affected links, readers or executable examples, including failure cases. |
| Local C++ or lifecycle | Build the target and use focused Automation or PIE. Exercise early exit, teardown and repeat when ownership changes. |
| Presentation, input or saved assets | Reopen changed packages. Verify actual gameplay states through normal entry with representative inputs, rendered frames or listening checks as relevant. |
| Shared systems, generation, saves, travel, rewards | Run full Automation at integration. Cover affected seeds, interrupted and repeated actions, isolated prior and new saves and single delivery as applicable. |
| Cook, packaging or runtime dependencies | Test affected routes in the actual packaged build. Check pass markers and exit codes. Follow [packaged run limits](../../AGENTS.md#unreal-gameplay-verification). |

Use the [test runner](../../Codex/UnrealMCP.md#automation) for closed-editor checks. Attribute evidence to its actual revision, environment and scenario. Reuse unaffected evidence only with that scope clear. Inspect new warnings and incomplete work. Human acceptance remains separate.

## Manual PIE checks

When a manual PIE check requires the user, give the steps and expected result. Ask whether it passed, failed with details, or is deferred. Keep dependent acceptance pending until the user answers.

When the user's manual acceptance completes a roadmap step, record the verdict and apply the [test build cleanup rule](#test-build-cleanup-after-roadmap-acceptance) in the same closeout.

## Test build cleanup after roadmap acceptance

- Keep each step's packaged test builds and intermediate cook and staging outputs in step-specific directories under `GirlSavior/Saved/`. Record the output paths and build commands in the step's execution record. Store acceptance evidence and reusable test fixtures outside directories that will be deleted. Link the acceptance results to the retained evidence.
- Once the implementation is complete and acceptance is recorded, delete that step's local test builds, their cook and staging copies, and the generated `Intermediate` folders left by those builds and their isolated test profiles under `GirlSavior/Saved/`. Include superseded attempts. Do this during the same closeout and verify the build files and those `Intermediate` folders are gone. Use the latest acceptance record when the roadmap summary lags behind. For a shared output path, verify that its current build files belong to the accepted step before deleting them.
- Keep build fingerprints, logs, test results, captures, and save fixtures needed for later checks. If a compatibility or other regression check needs an exact old build, record its path, purpose, and removal condition in the open item. Delete the build when that dependency ends.
