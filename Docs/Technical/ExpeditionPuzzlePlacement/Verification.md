# Step 69 verification

Planned checks. Retain the build revision, catalog, card, replay flag, level, seed, size, layout, room IDs, selected families, gate link, fallback and failure reason. Compare the same inputs before and after the change. Keep [representative layouts](../../../.agents/skills/girlsavior-expedition-content-validation/references/generated-layout-review.md) for rendered review.

| Check | Expected evidence |
| --- | --- |
| Extend [Table launch tests](../../../GirlSavior/Source/GirlSavior/Tests/RuntimeExpeditionTableLaunchTests.cpp) and challenge fixtures | At 29 rooms reject a gate. At 30, 40, 41 and 50 require exactly one. Reject a missing terminal even with a transit puzzle. Use synthetic fixtures for sizes outside normal progression and label them separately. |
| Seven cards plus both weapon replays, levels 1–10, seeds 0–63 | Compare all 5,760 normal requests. Report failures and reserves in the denominator. Every supported request must produce the correct counts and preserve its budget. Count gate families, terminal families, spurs, combats and traps per profile. Investigate absent eligible families and selection bias separately from mandatory counts. |
| Targeted draws | Demonstrate each of four families as the sole terminal, both blockers, Plates with each blocker and a four-spur map. Repeat identical inputs. Force the first blocker to fail, then both, then remove all terminal candidates. Verify legal retries and clean refusal when exhausted. |
| Regression inputs | Compare Hunt seed 0 at 15 and 46 rooms, level 8 seeds 0 and 4, a split rescue at 50 and both 33-room resource replays. Preserve the new role counts even if geometry changes. Verify repeated seeds and old frozen records independently. |
| Rendered PIE and Win64 Development | Enter via Camp doors for all nine profiles. Walk both paths where available. Skip every side room. Retreat before solving with dash unavailable, solve, leave the chest shut and finish the mission. Check player and pursuer collision, return passage and normal extraction. |
| Checkpoint and suspension | Resume unsolved, solved with closed chest and after claim, including a gate and Plates solved in either order. Reopen after process restart and switch between suspended missions. Confirm identical room IDs, independent puzzle states and one award per chest. Load pre-change short and long saves. |

Run focused Automation then the full GirlSavior suite. Follow [fixture guidance](../Lessons/FixturesAndEvidence.md#choosing-fixtures-and-reading-test-results). Use isolated saves and verify the effective 120 FPS cap for routine packaged runs. Record uncoached recognition of the mandatory gate, optional detour and retreat path. Compare completion time and loot on matched routes. Obtain player acceptance before [test build cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance).

## Required skills

Use `ue-run-tests` for Automation, `girlsavior-expedition-content-validation` for the sweep, `girlsavior-puzzle-design` for player checks and `ue5-performance-packaging` for Win64.
