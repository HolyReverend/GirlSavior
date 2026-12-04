# Implementation lessons

These lessons include the 1 December 2026 technical debt follow-up and later verified fixes. Read the topic relevant to the change. The [implementation rules](ImplementationRules.md) and [campaign storage contract](SaveSystem/Storage.md) describe the current project requirements.

| Topic | Lessons |
| --- | --- |
| Save latency, history growth, commit verification and checkpoint retries | [Campaign storage](Lessons/CampaignStorage.md) |
| C++ ownership, Blueprint identity, saved world authoring and navigation | [Code and saved assets](Lessons/CodeAndSavedAssets.md) |
| Choosing fixtures, interpreting success and checking packaged runs | [Fixtures and evidence](Lessons/FixturesAndEvidence.md) |
| Instanced visuals, replay state and selection thresholds | [Presentation and selection](Lessons/PresentationAndSelection.md) |

## Follow-up evidence

The local record is `Reports/Project/Report_Project_2026_12_01_15_47_TechnicalDebt.md`. Its supporting run directories under `GirlSavior/Saved/TechnicalRefactor/` include `DebtStep1PinnedRed`, `DebtStep1PinnedGreen`, `DebtStep2DiskBatched`, `DebtStep3Final` and `DebtVerifiedPackage`. These project-local artifacts record the benchmark inputs, fault checks, authored asset checks and packaged restart results.
