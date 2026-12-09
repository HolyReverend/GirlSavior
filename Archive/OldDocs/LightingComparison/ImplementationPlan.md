# Step 25 · Torch and campfire lighting

Historical record of the Step 25 comparison. Procedures and settings below describe the experiment. Historical output paths identify the original local files. [Accepted baseline](../../../Docs/Technical/LightingBaseline.md) · [Retained material](../../LightingComparison/README.md)

## Outcome

Compare three renderings of the same scenes from the gameplay camera. Keep the floor, routes, silhouette, warnings and separate campfire protection boundary readable. The [roadmap](../../../Docs/Technical/Roadmap/PlayableBaseline.md#step-25) calls for a baseline chosen from paired footage and frame times. [Lighting design](../../../Docs/GameDesign/Mechanics/Lighting/Lighting.md) · [Calibration](../../../Docs/GameDesign/Mechanics/Lighting/LightingTuning.md) · [Acceptance scenes](../../../Docs/GameDesign/Mechanics/Lighting/LightingAcceptance.md)

UE 5.9 Preview CL 60738873 and the Step 24 playable loop are the starting point. The project already owns Torch attachment and radius in `AGirlSaviorCombatEncounter`, flame and fade in `AGirlSaviorExpeditionCampfire`, the protection volume in `AGirlSaviorSafeArea`, and Camp composition in `CampPrototype`. Authored settings and save data remain the inputs. Permanent Torch progression, Camp expansion, baked lighting, hardware-traced candidates and finishing the environments belong to their respective later work. [Current architecture](../../../Docs/Technical/Architecture.md) · [Rendering options](LightingRenderingOptions.md) · [GS-026](../../../Docs/OpenItems/GS-026-TorchAndCampfires.md) · [GS-043](../../../Docs/OpenItems/GS-043-GraphicsPerformanceBudget.md)

## Work order

| Pass | Output and owner | Check before the next pass |
| --- | --- | --- |
| 25A | The primary implements a Development launcher and captures the saved configuration, Direct and Lumen Lite. [Profiles](Profiles.md) | Every run identifies its executable, map, settings and evidence directory. Effective GI switches for Direct and Lite are recorded, with hardware tracing excluded. |
| 25B | The primary authors the shared fill material and connects Torch and small campfire presentation. [Local fill](LocalFill.md) | The light follows the existing sources and lifecycle. The focus tests and UE build pass. The closed-door comparison checks for leakage. |
| 25C | The primary and Unreal QA run fixed and normal-entry cases, including Camp and the active hearth. [Scenarios and measurements](VerificationProtocol.md) | Record what actually ran, with phase, camera, coverage and comparable frame times. |
| 25D | The primary records the evidence and applies the selection rule. Player acceptance closes the roadmap step. [Execution record](Verification.md) | A profile qualifies on the control PC and satisfies the visibility and protection checks. Keep test builds until player acceptance. |

## Required skills

- `stage-orchestrator` and `writing-plans` for dependency order, technical contracts and evidence.
- `ue-lighting-and-lumen` and `girlsavior-art-direction-and-readability` for the renderer and gameplay-camera criteria.
- `ue-materials-rendering`, `ue-actor-component-architecture` and `unreal-engine-skills-for-codex:unreal-mcp` for local light setup and Unreal authoring.
- `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for editor, standalone and Win64 checks.

