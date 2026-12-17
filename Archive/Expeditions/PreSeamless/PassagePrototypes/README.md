# Retired passage experiments

Archived after acceptance of Step 62 on 17 December 2026. Paths here are relative to the old `GirlSavior/` directory. These files are historical inputs only. They assume the single entrance layout. Do not copy their worlds, controllers or saves into the active project.

| Retired | Current coverage |
| --- | --- |
| GirlSaviorWalkProbe, RunSeamlessWorld, CheckSeamlessWorld, StartSeamlessWorldPIE, AuthorSeamlessWorld, SeamlessMock and MockDestination.cpp.txt | [Integrated door checks](../../../../GirlSavior/Tests/RunPassage61.ps1) exercise the real passage, delayed gate, rejection and reversal. The isolated Step 54 geometry test remains separate. |
| GirlSaviorLiveWalkProbe, RunLivePassage, StartLivePassagePIE and ColdRead.inl.txt | [Roster](../../../../GirlSavior/Tests/RunIntegratedRoster62.ps1) and [restart checks](../../../../GirlSavior/Tests/CheckRestarts62.ps1) cover real admission and Main Menu Continue. The former cold-read shortcut was restricted to initial entry and bypassed the ordinary menu. |
| RunRoster.ps1 | RunPassage61.ps1 with `-Step62` retains the scenarios plus current controls and captures. |
| Two empty Save translation units | The actual conversion sources were already [archived](../Tests/). |

[Current path](../../../../Docs/Technical/SeamlessExpeditions/Refactor.md#live-path)
