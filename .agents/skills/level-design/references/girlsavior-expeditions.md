# GirlSavior expedition design and review

Read the owning rules for [expedition layouts](../../../../Docs/GameDesign/Mechanics/Expeditions/ExpeditionLevelDesign.md), [room art](../../../../Docs/GameDesign/Mechanics/Expeditions/AbyssRoomDesign.md), [difficulty](../../../../Docs/GameDesign/Mechanics/Expeditions/ExpeditionDifficulty.md), [rescue](../../../../Docs/GameDesign/Mechanics/Expeditions/HeroineRescue.md) and [extraction](../../../../Docs/GameDesign/Mechanics/Expeditions/ExpeditionReturn.md). For Unreal blockout, navigation or editor work, follow the [project skill routing](../../../../Codex/UnrealSkills.md#level-design).

## Route and room modules

- Start with authored rooms and a planned order. For the first branched route, introduce enemy roles before the fork. Mark the risk and reward before the choice. The quieter and riskier branches meet at the same objective and stay in the same difficulty stage. Put a quiet approach before the rescue so the player can see the objective and way out.
- Give each reusable room a role, stable ID, compatible door positions and directions, visible safe space at the entrance, routes around cover, and boundaries for camera and navigation. Only select room variants that fit the neighboring doorways and support the planned enemy roles. The player needs space to evade when the dash is on cooldown.
- For ordinary combat rooms, plan two possible reinforcement approaches that lead to the arena. At the rescue arena, keep at least one approach usable while the forward exit is locked. Check attack cues, exits and available cover from the gameplay camera with the base Torch. Check navigation across open doors, the actual reinforcement approaches and room transitions in Unreal.
- For partial procedural assembly, keep the mandatory sections, exits and objective gate in the route template. Swap compatible authored rooms within the designated slots. Include the chosen room IDs and connections when reviewing a generated route so the layout can be reproduced.

At a fork or merge, capture the decision from both travel directions with the usual camera and Torch. Record which landmark is visible before the threshold, what each opening communicates, and the first place the player hesitates. Check retreat from the objective with the forward gate closed as well as renewed approach to the objective. Read the [navigation layout](../../../../Docs/GameDesign/Mechanics/Expeditions/ExpeditionNavigationLayout.md) for the approved signs and placements. Use [expedition pacing](../../girlsavior-expedition-pacing/SKILL.md) when the observed issue spans the whole run.

## Extraction checks

| Route check | Pass condition |
| --- | --- |
| First visit | The early extraction point is in a marked, mandatory quiet room after the first fights and before the fork. The player can use it on arrival. |
| Either branch | Each branch reaches the shared objective. Both preserve a way back to the early extraction point under the relevant door states. |
| Rescue in progress | With the forward gate closed, the player can leave the rescue arena and reach the early extraction point. Loss of that return path fails the GirlSavior route check. |
| Objective complete | The forward gate opens onto a short, quiet route to a separate final extraction point. The final point is unavailable before objective completion. |

Run the bundled graph checker on a connected route model. Model objective completion as a separate action. For the unfinished-objective check, trace directed, open links from each branch and the rescue arena back to the early exit with the final gate closed. Also verify that neither branch reaches the final exit before the gate opens. A general graph PASS with a missing return path warning fails the project check. Run the beat-chart check for each materially different branch.

Use [the worked route](../assets/girlsavior-two-branch-route.md) as a starting point. Report the checked door states and the result of each extraction check. Treat camera readability, collision, enemy navigation and pressure as playtest checks in Unreal. [Expedition pacing playtest](../../../../Docs/OpenItems/GS-006-ExpeditionPacing.md)
