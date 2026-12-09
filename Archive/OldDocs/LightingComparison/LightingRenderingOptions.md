# Dynamic lighting candidates

Historical record of the Step 25 comparison. Procedures and settings below describe the experiment. Historical output paths identify the original local files. [Accepted baseline](../../../Docs/Technical/LightingBaseline.md) · [Retained material](../../LightingComparison/README.md)

Working hypotheses for the Torch, expedition campfire and Campfire. Use [lighting design](../../../Docs/GameDesign/Mechanics/Lighting/Lighting.md) for visibility and appearance. Use the [performance budget](../../../Docs/GameDesign/ArtAndPerformance/PerformanceBudget.md) and [acceptance method](../../../Docs/Technical/GraphicsPerformanceAcceptance.md#lighting-comparison) for metrics and target hardware.

Unreal 5.9 uses DX12 and SM6 on Windows. The checked-in configuration enables Lumen GI and reflections, Virtual Shadow Maps, Mesh Distance Fields, Substrate and ray tracing support. Static lighting is disabled. Record the active trace path in the running build. Use the accepted moving Torch and small campfire as the comparison baseline. [Engine configuration](../../../GirlSavior/Config/DefaultEngine.ini) · [Torch baseline](../../../Docs/Technical/TorchAndCampfires/Torch.md#8a-execution-record--2026-12-01)

## Candidates

### Direct dynamic light

Control case. Use ordinary dynamic sources with tuned falloff and a limited shadow count. Direct lighting responds to moving lights and repositioned decor, with deep shadows under props or around clothing that may need art direction. Measure the cost of the lit area and moving shadows. Account for these costs in Lumen comparisons as well. [Virtual Shadow Maps](https://dev.epicgames.com/documentation/en-us/unreal-engine/virtual-shadow-maps-in-unreal-engine)

### Lumen indirect light

Use direct light and ordinary shadows for direction and contact, with Lumen bounce to tie floor, props and walls together. Indirect light can follow Torch movement and changed room layouts, and warm the Campfire area around furniture and canopy. Thin or open geometry can leak light into hidden rooms. Indirect light may lag on dash or arch transitions.

Test a reduced Lumen profile (Lumen Lite) with simple reflections first. Inspect Final Gather and scene update costs. Increase reflection quality where it materially changes the scene or material from the gameplay camera. Measure the heaviest supported combination of moving decor, overlapping emitters and Torch shadows. [Lumen overview](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-global-illumination-and-reflections-in-unreal-engine) · [Technical limitations](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-technical-details-in-unreal-engine) · [Performance guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-performance-guide-for-unreal-engine)

### Local material fill

Use ordinary dynamic light for direction, shadows and contact. Add soft fill in shared materials near the Torch or campfire. Falloff and surface orientation control the transition. Tune hero fill and occluded props separately where useful. Check the mix of the two sources around upholstery, floor and the protection boundary. A distance-only mask leaks through walls. Unrestricted fill loses material separation, contact shadows and convincing highlights on metal, glass and wet stone.

Keep fill local and preserve dynamic shadows where they show contact. Compare direct lighting alone with direct lighting plus local fill without Lumen GI. Consider a shader-only prototype if it preserves openings, height changes and material differences with ordinary authoring settings. [Material Parameter Collections](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-material-parameter-collections-in-unreal-engine)

### Baked static base with dynamic sources

Separate experiment for the fixed Camp or an authored room. Bake indirect color and stable shadows for static geometry. Preserve dynamic Torch, doors and campfires. Track preparation time, storage and VRAM. Check every opening state. Rotated modules, moved props and changed protection can make baked lighting disagree with the current room.

True lightmaps require a separate configuration. The project currently disables baking and Lumen GI does not use lightmap contributions. For variable rooms, consider local AO or artist-authored material masks, subject to the same wall occlusion and visibility checks. [Static light mobility](https://dev.epicgames.com/documentation/en-us/unreal-engine/static-light-mobility-in-unreal-engine) · [Lumen and static lighting](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-global-illumination-and-reflections-in-unreal-engine)

### Hardware ray tracing

Evaluate Lumen's software tracing against its hardware path, or compare the shadow of one chosen light against ordinary dynamic shadows. Possible improvements include floor contacts, soft Campfire shadows, the response to moved props and reflections on wet or polished surfaces. Check noise in motion and disclosure of hidden geometry. Assess GPU support, moving scene and skeletal mesh update costs, overlap, geometry complexity and effect coverage.

Compare the Campfire bowl, table legs and canopy before trying the same shadow on the Torch during combat. Use simple light for secondary props, gun flashes and sparks. A dedicated quality profile requires a visible gameplay-camera improvement that justifies the cost. The baseline profile still needs readable contacts, threats and boundaries. [Lumen trace paths](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-technical-details-in-unreal-engine) · [Shadowing](https://dev.epicgames.com/documentation/en-us/unreal-engine/shadowing-in-unreal-engine) · [Ray-tracing performance](https://dev.epicgames.com/documentation/en-us/unreal-engine/ray-tracing-performance-guide-in-unreal-engine)

## First comparison

Compare Lumen Lite against direct dynamic light with local material fill. Use ordinary direct dynamic light as the control. If both candidates meet 60 FPS, prefer the clearer space and combat cues. Evaluate individual hardware-traced effects afterward. Try baked lighting separately on a fixed authored area. [GS-026](../../../Docs/OpenItems/GS-026-TorchAndCampfires.md)

## Comparison scenes

Use the same scenes, camera, exposure, content and native 2560 × 1440 on the [control PC](../../../Docs/GameDesign/ArtAndPerformance/PerformanceBudget.md#контрольные-пк). Pair still captures with motion footage. Measure combat and room transitions, lighting pass costs and resident memory against the shared GPU budget and its direct-light, shadow, reflection and fill categories.

| Scene | Compare |
| --- | --- |
| Crate, column and closed door | Floor readability and contacts in soft shadow, plus darkness beyond the door. |
| Dash through arch and crowded fight | Hero, threat and escape cues. Inspect flicker, delayed light and frame-time spikes. |
| Torch overlapping a small campfire | Floor, hero and protection boundary with both sources active. |
| Occupied Camp | Volume of bowl and canopy. Keep routes to the Table, Workshop and heroines readable. |

[Design acceptance scenes](../../../Docs/GameDesign/Mechanics/Lighting/LightingAcceptance.md) · [Performance acceptance](../../../Docs/Technical/GraphicsPerformanceAcceptance.md#lighting-comparison)
