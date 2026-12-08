# Step 22 execution and acceptance

[Implementation plan](ImplementationPlan.md) · [Verification matrix](Verification.md) · [GS-020](../../OpenItems/GS-020-RelationshipsPlaytest.md)

## Baseline and scope

Implementation started on 2026-12-08 from `bfcdff7` with pre-existing narrative, Step 21 dialogue asset and test edits, and the uncommitted Step 22 plan. The main checkout contains the plan and the current introduction. Implementation stayed in that checkout. Step 23 owns the ring handover and rank purchases.

The pre-change Editor module was pinned in `GirlSavior/Saved/Relationships/22A/V14EditorReader/`. Copied v14 banks under `22A/V14Banks/` include the genuine Step 21 Editor story draft, packaged completed introduction, active expedition and unread-result cases. The original Step 21 Win64 archive was cleaned up after its acceptance.

| Pass | Implementation | Evidence status |
| --- | --- | --- |
| 22A | Native relationship projection, v15 story fields and scene write handling | `22E/Build04.log` reports a successful Editor build. Scene writes and the genuine Editor v14 draft passed in `22E/Automation01/`. |
| 22B | Qualification in the verified expedition settlement and targeted regression fixture | The native qualifying expedition test passed, including incomplete endings, defeat after completion with no support, and exact retry. |
| 22C | Five Russian source CSVs and scene registrations | All five saved DataTables matched their source. The saved graph test walked both branches and defer and restored them by ID. The Table backdrop was captured after the editor world began ticking. [Asset import](../../../GirlSavior/Saved/Relationships/22A/Import02.log) |
| 22D | Campfire Stories, Liora's topic list and both reader entry points | Physical E, mouse journal, route talk, trust completion, cold resume and keyboard navigation passed in rendered PIE. |
| 22E | Editor Automation, rendered PIE, packaged gameplay and player acceptance | Editor Automation, archive and packaged save checks passed. The player accepted the new conversation. The full played expedition and branch matrix stays on GS-020. |

Builds and editor runs use step-specific output under `GirlSavior/Saved/Relationships/`. A scoped compilation attempt against a partially changed Camp interface failed. The work then compiled after the Camp writer completed. The separate pre-change red test was unverified. The playable baseline links to the recorded verdict.

The expanded `22E/Automation02/` run surfaced the known cross-target UE 5.9 `FText` tag-size mismatch when the Editor read Win64 report banks. The Win64 banks are kept for the packaged compatibility probe. The Editor check uses the genuine Editor draft. Judge localized report labels in the original target environment as documented in [fixture guidance](../Lessons/FixturesAndEvidence.md#choosing-fixtures-and-reading-test-results).

The first Win64 packaging attempt failed when Unity grouped two opt-in expedition probes with identical private names. The Resource Gathering probe now keeps its helpers in an owner-specific namespace, following the [Unity cleanup rule](../Lessons/CodeAndSavedAssets.md#moving-c-ownership-while-preserving-saved-assets).

## Win64 package and save checks

- The final Development archive completed with exit 0. Its manifest contains `CampPrototype`, the Campfire and heroine widgets, the reader, both backgrounds, and all five new dialogue packages. The final archive reused the verified cook after the code-only focus fix. [Cook](../../../GirlSavior/Saved/Relationships/22E/Win64BuildCookRun04.log) · [Final stage and archive](../../../GirlSavior/Saved/Relationships/22E/Win64BuildCookRun05.log) · [Manifest](../../../GirlSavior/Saved/Relationships/22E/Win64/Package03-Manifest_UFSFiles_Win64.txt)
- The final executable SHA-256 is `C97F6A7946D87E5AE757C5B3474B67254A222CCC4D9A9E1386794E95501D6202`. The project container TOC SHA-256 is `AFAC7E7165EECD736D97E305020A5288F9C85A94B8BEF1EB0D2BA14A6B8FB407`.
- The final package read four same-target v14 pairs, preserved the existing dialogue checkpoint, verified campaign facts and localized report labels, and wrote and reopened v15 partner copies. The four original pairs retained identical bytes. The explicit pass marker and exit 0 are present. [Packaged v14 check](../../../GirlSavior/Saved/Relationships/22E/Win64/V14Probe03.log)
- The pinned v14 Editor reader opened its genuine v14 draft and rejected the pair carrying a newer v15 bank. Both runs exited 0 with the expected status and unchanged hashes for both banks. [v14 reverse check](../../../GirlSavior/Saved/Relationships/22A/V14Reverse/Results.json)
- A separate launch of the actual Camp map with the completed-introduction v14 pair reported a ready campaign, preserved both bank hashes, and exited 0. [Cold Camp result](../../../GirlSavior/Saved/Relationships/22E/Win64/CampCold01/Result.json)
- A fresh Editor build without Unity compiled 246 actions. The final Editor build succeeded after the focus correction. Its same-target Automation run completed all 230 tests, including 10 with warnings. There were zero failures or unfinished tests. The compatibility check used the real Editor v14 draft and verified an explicit write to the other bank. [Fresh Editor build](../../../GirlSavior/Saved/Relationships/22E/Build05Fresh.log) · [Final Editor build](../../../GirlSavior/Saved/Relationships/22E/Build07FocusRing.log) · [Automation06](../../../GirlSavior/Saved/Relationships/22E/Automation06/index.json)
- On the fresh module, rendered PIE entered the real Camp and showed the resume prompt at the saved Campfire. The readiness check staged the pawn near the actor and exited 0 with both v14 banks unchanged. An earlier synthetic E attempt did not open the panel. The readiness check exercises launch and the prompt. Player input and focus require their own evidence. [PIE readiness](../../../GirlSavior/Saved/Relationships/22E/QA/Fresh02/Readiness/Result.json)
- The 1280×720 floating PIE run used physical E and keyboard navigation at the Campfire. It resumed the real v14 draft and completed the introduction once, creating v15 generation 24 from v14 generation 23 and restoring walking at the same location. The existing progression panel reopened through E. The journal click harness stopped at a zero cached widget rectangle before dispatching that click. [Physical PIE run](../../../GirlSavior/Saved/Relationships/22E/QA/FreshPhysical01/Trust/Result.json)
- A second physical run verified the Stories journal by mouse, Liora's two topics, ordinary talk replay, an interrupted trust visit, and one explicit trust completion. Liora's prompt changed from personal event to ordinary talk at the same meeting. The reopened Campfire exposed a Tab focus problem. A clean process then cold-loaded trust, showed the journal objective and two completed episodes, and opened the separate Table with Liora's rank-0 support card. [Trust visit](../../../GirlSavior/Saved/Relationships/22E/QA/FreshPhysical02/Trust/Result.json) · [Cold trust](../../../GirlSavior/Saved/Relationships/22E/QA/FreshPhysical02/ColdTrust/Result.json)
- The corrected Tab order passed with physical input in 1280×720 and 1920×1080 floating PIE. Tab and Shift+Tab move between the Campfire tabs, Enter opens Stories and Esc returns to the same meeting. The final 1280×720 run verified a visible focus outline on both tabs before activation. The trusted banks stayed identical and the Table preparation entry still worked. [Wide keyboard run](../../../GirlSavior/Saved/Relationships/22E/QA/FreshPhysical02/ColdKeyboardWide/Result.json) · [Final focus run](../../../GirlSavior/Saved/Relationships/22E/QA/FreshPhysical02/VisibleFocus/Result.json)

## Player checklist

The [after-introduction launcher](../../../GirlSavior/Saved/Relationships/22E/Manual/Play22AfterIntroduction.cmd) starts from a genuine packaged v14 save with Liora's introduction complete. The [fresh campaign launcher](../../../GirlSavior/Saved/Relationships/22E/Manual/Play22Fresh.cmd) includes the rescue and Campfire introduction. They use separate saves. Exit the game before relaunching the same profile.

1. At the Campfire, open «Истории». Find Liora near the Expedition Table, repeat «Заметки о маршрутах», then finish «Старая схема». Confirm that the journal now asks for an expedition with a completed main objective.
2. Start «Сбор ресурсов». On the first attempt, return through the early exit after one marked cache. On the next, collect both marked caches and die before extraction. Dismiss each report and compare the journal and Liora's topics. The second report should open «Разговор о сближении». Liora can remain out of both support slots on these runs.
3. Postpone once and reopen the same conversation. Choose a relationship reply, save and return before the ending, then relaunch. Check that the topic offers to resume and that the branch appears in the journal only after explicit completion. Liora's support should stay available.

The launchers require a rebuilt Win64 archive after local cleanup. [Full verification matrix](Verification.md#scenario-checks)

## Player verdict

**Accepted on 2026-12-08.** The player confirmed that the new conversation worked and requested acceptance and cleanup. The report did not identify particular replies, endings or reload cases. The remaining gameplay checks stay on [GS-020](../../OpenItems/GS-020-RelationshipsPlaytest.md).

## Cleanup after acceptance

Removed the three Step 22 Win64 archives and their staging copies, the verified Windows cook, intermediate files and caches generated by isolated test runs, and the temporary v14 reader copies. Retained the player's save banks, reusable fixtures, reports, screenshots, package fingerprints and final package manifest.
