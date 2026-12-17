# Procedural object studies

Each folder preserves the source of one Unreal experiment. The two Lab projects are independent of the game module. Original, Candidate, Instrumented and Bench folders are snapshots for comparison. The production test runners remain in GirlSavior/Tests and native automation remains in GirlSavior/Source.

| Study | Local result | Method |
| --- | --- | --- |
| SurfaceAudit15 | [Wall, floor and gate](Results/SurfaceAudit15/Compare.html) | [Surface audit](../../../Docs/Technical/AbyssWalls/SurfaceAudit.md) |
| RingStone15 | [Rings and stone](Results/RingStone15/Compare.html) | [Follow-up](../../../Docs/Technical/AbyssWalls/SurfaceAudit.md) |
| ChestLab | [Closed](Results/ChestLab/Closed.png) · [Open](Results/ChestLab/Open.png) | Studio renders |
| ChestAudit15 | [Reward chests](Results/ChestAudit15/Compare.html) | [Chest audit](../../../Docs/Technical/AbyssChests/SurfaceAudit.md) |
| WallLab17 | [Relief](Results/WallLab17/Compare.html) | [Wall study](../../../Docs/Technical/AbyssWalls/ReliefExperiment.md) |
| ClothLab17 | [Fabric](Results/ClothLab17/Compare.html) | [Cloth study](../../../Docs/Technical/ClothExperiment.md) |

Results is local and ignored by Git. It holds the populated viewers, data, selected evidence and isolated Content fixtures. The HTML beside the scripts is a source template. Preserve Results separately when moving machines.

For a rerun, use `python GirlSavior/Tests/ProceduralObjects/Stage.py ClothLab17` from the repository root, substituting the study name. This copies sources and available lab fixtures into a fresh `GirlSavior/Saved/<study>` folder. Run scripts from that copy to preserve their original relative paths. Rebuild executables and regenerate captures as needed. Historic instrumentation can modify game sources or assets. Review its assumptions against the original revision before running it. Stage.py only copies files.
