# Technical implementation rules

Use these rules when planning or carrying out work on Unreal code, assets, configuration, builds, tests, or the editor.

Open the [technical planning guide](../../Codex/TechnicalPlanning.md) only when the task includes writing or revising a technical plan. When implementing an existing plan, start with its `ImplementationPlan.md` and follow the links for the assigned work.

## Project approach

- Use the engine version recorded in the current architecture. The task-specific guides below define C++/Blueprint responsibilities and data authoring.
- Before Unreal work, read the [current architecture](Architecture.md) and [Unreal skill routing](../../Codex/UnrealSkills.md) once. Use already loaded context when a skill asks for it. Open only the relevant stage sections or guides. A prerequisite link does not require reading or replaying completed stages.

| Work | Read when needed |
| --- | --- |
| C++ implementation, refactoring, code review, or Blueprint integration | [C++ and Blueprints](../../Codex/Cpp.md) |
| Gameplay data, tuning, or content variants | [Data-driven design](../../Codex/DataDriven.md) |
| New folders, files, or assets inside `GirlSavior/`, or naming gameplay classes and Blueprints | [Project layout and naming](../../Codex/ProjectLayout.md) |

## Architecture maintenance

After each Unreal task, review [Architecture.md](Architecture.md) against the completed work. Update affected file responsibilities, relationships, assets, configuration, and integration contracts. Describe the verified current implementation and keep it concise. Edit the file when its contents need to change.

## Lessons from previous work

Before implementing, auditing, or refactoring, read the lessons that apply to the affected systems. When you document a reusable recommendation, add or update the link to its owning section here.

- Campaign saves and history. [Work during active play](ImplementationLessons.md#moving-work-out-of-active-play) · [History growth and disk cost](ImplementationLessons.md#planning-for-history-growth-and-disk-cost) · [Commit failures and retries](ImplementationLessons.md#preserving-the-commit-boundary-during-failures)
- C++ ownership and reflected identities. [C++ and saved assets](ImplementationLessons.md#moving-c-ownership-while-preserving-saved-assets)
- Test data and verification. [Fixtures and test results](ImplementationLessons.md#choosing-fixtures-and-reading-test-results)
- Progression formulas and room variants. [Discrete thresholds and room eligibility](ImplementationLessons.md#discrete-thresholds-and-room-eligibility)

## Comments

- Follow the [naming and self-documenting code rule](../../AGENTS.md#unambiguous-naming-and-self-documenting-code). Write C++ comments in clear, simple English and keep them consistent with the implementation.
- For every parameter of a new Data Asset, write a Russian comment explaining what the parameter controls and how it affects behavior. Cover nested parameters as well. Put the comment on the corresponding C++ property or in the Blueprint variable description, depending on where the parameter is defined. These parameter comments use Russian even when the Data Asset class is written in C++.

## Manual PIE checks

When a manual PIE check requires the user, give the steps and expected result. Ask whether it passed, failed with details, or is deferred. Keep dependent acceptance pending until the user answers.
