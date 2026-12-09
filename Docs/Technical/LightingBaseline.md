# Lighting baseline

## Player verdict

On 2026-12-09 the player selected **Lumen Lite** for normal play. The comparison used the closed and open gate, a dash across the threshold, and the Shooter warning and shot in overlapping Torch and small campfire light. The RTX 5080 diagnostic runs give a local reference. Frame budgets and supported quality checks on RTX 4060 and RX 6600 remain open. [Comparison record](../../Archive/OldDocs/LightingComparison/Verification.md) · [Retained material](../../Archive/LightingComparison/README.md) · [GS-043](../OpenItems/GS-043-GraphicsPerformanceBudget.md)

## Rendering

The project configures software-traced Lumen diffuse global illumination and screen-space reflections, with hardware tracing for Lumen and ray-traced shadows disabled. Global illumination and reflections use the Medium groups across quality presets. Other graphics groups, including shadows, continue to scale with the preset. Fixed exposure, 100% render scale, disabled dynamic resolution, disabled VSync and uncapped frame rate were comparison controls. Normal play follows authored exposure and the game's resolution and frame-rate settings. [Engine configuration](../../GirlSavior/Config/DefaultEngine.ini)

The Torch and each fire supply the direct light. The small campfire's protection is a separate gameplay boundary. Check that the closed opaque gate conceals the next room, the Torch lights the walkable threshold through an open gate, and the hero, warning and route remain readable during a dash and in overlapping light. [Lighting design](../GameDesign/Mechanics/Lighting/Lighting.md) · [Acceptance scenes](../GameDesign/Mechanics/Lighting/LightingAcceptance.md)

## Win64 verification · 2026-12-09

On RTX 5080, ordinary Win64 Development launches reached the main menu with a fresh profile and with isolated Low and Maximum settings. All three kept Medium GI and reflections. Readback confirmed the Lumen Irradiance Volume gather, the 2048 surface cache and SSR quality 2. The saved profiles kept their separate render scale, VSync and frame-rate caps. [Fresh profile](../../Archive/LightingComparison/Evidence/Runs/LumenLiteBaseline/FinalMenuClean/Run.log) · [Low profile](../../Archive/LightingComparison/Evidence/Runs/LumenLiteBaseline/FinalMenuLow/Run.log) · [Maximum profile](../../Archive/LightingComparison/Evidence/Runs/LumenLiteBaseline/FinalMenuEpic/Run.log)

A live scalability switch through the engine console kept Lumen Lite while other graphics groups changed from Maximum to Low and back. [Scalability switch](../../Archive/LightingComparison/Evidence/Runs/LumenLiteBaseline/FinalMenuChange/Run.log)

The saved room-connection fixture passed with the same renderer configuration. The A2 grounded sidestep cleared the warning during dash cooldown and preserved health and barrier. The static closed and open gate captures were written. [Room fixture](../../Archive/LightingComparison/Evidence/Runs/LumenLiteBaseline/FinalRooms720/Run.log) · [Build fingerprint](../../Archive/LightingComparison/Evidence/Runs/LumenLiteBaseline/Build/ExecutableSHA256.txt)

## Remaining verification

- Verify dense combat, doors, transitions, CPU/GPU timings and memory on the target PCs. [Graphics performance acceptance](GraphicsPerformanceAcceptance.md) · [GS-043](../OpenItems/GS-043-GraphicsPerformanceBudget.md)
- Check the finished Camp art and first ignition from the normal entry, the hearth edge under live fire and checkpoint restoration. [GS-026](../OpenItems/GS-026-TorchAndCampfires.md)
