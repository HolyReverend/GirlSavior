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

## Expedition lighting research · 2026-12-15

The UE 5.9 Python commandlet loaded all seven `*Generated.umap` expedition maps, FixedTestExpedition, CampPrototype, Demo and MainMenu without saving. Each generated map has an enabled unbound Post Process Volume at full weight with manual exposure and bias 0, a Directional Light at 0.09, a Sky Light at 0.035 and two point lights at 850 or 900 each. None has an Exponential Height Fog or Sky Atmosphere actor. CampPrototype has Sky Atmosphere and Sky Light. Demo has both and Exponential Height Fog. These are saved actor settings. They do not measure illumination at the generated rooms or establish which lights contribute after play starts. Local inspection output is in `GirlSavior/Saved/LightingResearch1215/maps.log`.

The [Torch](../../GirlSavior/Source/GirlSavior/Encounters/GirlSaviorCombatEncounter.cpp) is a movable shadow-casting point light. The [catalog tests](../../GirlSavior/Source/GirlSavior/Tests/ExpeditionCatalogTests.cpp) specify 3600 lm, 110 cm above the pawn origin, a 22 cm source radius and 950 cm base reach. The holder's body shadow is deliberately disabled. Increasing source radius can soften shadows on nearby objects. It cannot restore that contact cue.

### What to isolate in the first comparison

Use the [design scenes](../GameDesign/Mechanics/Lighting/LightingAcceptance.md) with one seed, camera path, manual exposure and base reach. Capture a bright tile, a dark side of a column, the floor behind it and a concealed object behind a door. Repeat at rest, through a dash, then beside a lit hearth. Keep the hidden object indistinguishable from darkness until the opening exposes it.

1. **Check geometry before boosting bounce.** [Deep Masonry](../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorAbyssWalls.cpp) hides authored static meshes after installing procedural surfaces. Software [Lumen](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-technical-details-in-unreal-engine) relies on distance fields and has limited geometry support. Inspect Lumen Scene, Global Distance Field and Surface Cache with the door closed and open, including an off-screen occluder. If wall coverage is missing, test a simple static mesh representation for indirect lighting that preserves openings. Check the moving door separately. No leak has been established.
2. **Separate fill from softness.** Toggle the existing map lights by type to identify their contribution. Compare Torch Indirect Lighting Intensity at 1 and 1.5 with direct intensity fixed, then compare 22 and 35 cm Source Radius with bounce fixed. These are trial values. Watch for slow updates, lost contact and light across walls. [Virtual Shadow Maps](https://dev.epicgames.com/documentation/en-us/unreal-engine/virtual-shadow-maps-in-unreal-engine) use source size to control penumbra. Use the existing [post process volume](https://dev.epicgames.com/documentation/en-us/unreal-engine/post-process-effects-in-unreal-engine) to compress highlights only if bright tile detail still clips. Avoid raising the black floor globally.
3. **Light the air separately.** Try one weak Exponential Height Fog with Volumetric Fog per expedition world. Compare hearth scattering first, then add a small Torch contribution and check trails during dashes. Test volumetric shadows at the door and profile their cost. Keep short flashes out of the volume. [Epic's fog guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/volumetric-fog-in-unreal-engine) describes temporal artifacts and shadow cost. The [floor mist](../GameDesign/ArtAndPerformance/AbyssFog.md) needs separate local density control for the 0–4 m clearing and wakes. Keep [Sky Atmosphere](https://dev.epicgames.com/documentation/en-us/unreal-engine/sky-atmosphere-component-in-unreal-engine) for scenes with a visible sky.

UE 5.9 `Engine/Config/BaseScalability.ini` enables Lumen Irradiance Volume at Medium GI. Shadow levels 0 and 1 disable volumetric fog. Level 0 also sets `r.ShadowQuality=0`, confirmed in the [Low menu log](../../Archive/LightingComparison/Evidence/Runs/LumenLiteBaseline/FinalMenuLow/Run.log). Repeat the closed-door test on Low before relying on shadow occlusion. Preserve visibility rules without volumetrics. Compare GPU time with fog off, on and shadowed at matching resolutions on both target cards. No new rendered or performance comparison was run.

## Remaining verification

- Verify dense combat, doors, transitions, CPU/GPU timings and memory on the target PCs. [Graphics performance acceptance](GraphicsPerformanceAcceptance.md) · [GS-043](../OpenItems/GS-043-GraphicsPerformanceBudget.md)
- Check the finished Camp art and first ignition from the normal entry, the hearth edge under live fire and checkpoint restoration. [GS-026](../OpenItems/GS-026-TorchAndCampfires.md)
