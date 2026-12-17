# Abyss wall relief experiment · 17 December 2026

[Archived sources and staging instructions](../../../GirlSavior/Tests/ProceduralObjects/README.md). The Saved paths below describe the original run directories.

Compare the current wall with a single offset, 8/16/32-step parallax occlusion, a second surface layer, a baked tile and local subdivision. Evaluate Nanite displacement on an independent static control. Keep the production wall and settings untouched.

The working tree at `f44394e4303693014550d2ad4b83008e38a4b812` already contained unrelated camera, Camp and expedition changes. The test project under `GirlSavior/Saved/WallLab17/Lab` uses copies of the wall generator, material, instance and renderer settings. The procedural artist owns the study surfaces and local subdivision. The primary owns the test scene, builds, measurements and evidence review. A bounded worker prepares the local viewer.

## Controls

The [test scene](../../../GirlSavior/Tests/ProceduralObjects/WallLab17/Lab/Source/Lab/Measure.cpp) calls the room generator for one 24 m solid side, plain motif and seed 17. The base Torch settings are 3,600 lm, 950 cm attenuation radius, 22 cm source radius, linear colour (1, 0.72, 0.43). A fixed exposure and an identical floor isolate the wall. The first view uses the isometric gameplay distance and 45° field of view. The next two views hold the camera fixed and move the light. The fourth looks along the surface. This controlled scene excludes the player, live combat, camera cuts and room transitions.

| ID | Change | Useful comparison |
| --- | --- | --- |
| A | Production wall mesh and instance with procedural relief normals | Current reference |
| G | Tileable 512 × 512 linear RGBA map over 256 cm for broad wash, grain, tooling and height. Pits, dust and chips remain procedural. | A vs G tests replacing noise with a related baked finish. Individual marks differ. |
| B | Single height offset along the projected view ray | G vs B isolates one offset. |
| C, D, E | Fixed 8, 16 and 32 step ray searches, linear interpolation at the first crossing, same displacement scale and grazing clamp | Compare to G and each other. No self-shadowing, silhouette change or depth output. |
| F | Two fully evaluated procedural finishes with separate colour, roughness and height, mixed per pixel | A vs F tests this specific second layer. |
| H | Extra interior rings on broad outward stone faces. Keep the outer boundary fixed. | A vs H uses the same material. |

The [material authoring script](../../../GirlSavior/Tests/ProceduralObjects/WallLab17/Art/Author.py) gives G and B–E the same height source. G is a partial bake using periodic noise. Comparing POM directly to A also changes the texture. The [local subdivision](../../../GirlSavior/Tests/ProceduralObjects/WallLab17/Art/WallDetail.inl) is a separate geometry recipe. Treat Nanite as a static mesh study with its own control.

## Measurement method

The [fixed-view benchmark](../../../GirlSavior/Tests/ProceduralObjects/WallLab17/Benchmark.cpp) ran on UE 5.9 Win64 Development, DX12 SM6, RTX 5080, 2560 × 1440 at 100%, GI and reflections 1, VSync and frame limit off. The three launch orders were ABCDEFGH/N0/N, the reverse, then GCA/ E/N0/BHD/N/F. Each process loaded one wall, discarded 120 frames per view and recorded 300. Total 36,000 timed frames. Frame interval comes from elapsed core ticks, GPU time from the RHI. Average each process's 95th percentile separately. Whole-frame results include floor, lighting and engine work. Three process starts cannot establish small differences reliably.

RAM is process working set. VRAM is DX12 local segment usage for the process. Both were sampled once per view at frame 110. Procedural buffer bytes sum the allocated CPU vertex and index arrays. Construction timings average 80 fresh builds of the same side per launch without component creation. The static Nanite wall was prebuilt and has no comparable runtime generation cost.

| Variant | Frame ms | GPU ms | p95 ms | SM6 PS instructions | Surface reads | Generation ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| A | 5.707 | 3.802 | 8.379 | 422 | 0 | 0.216 |
| B | 5.357 | 3.649 | 5.813 | 347 | 2 | 0.176 |
| C | 4.863 | 3.558 | 7.005 | 360 | 9 | 0.182 |
| D | 5.323 | 3.704 | 6.735 | 360 | 17 | 0.199 |
| E | 5.013 | 3.791 | 6.419 | 360 | 33 | 0.176 |
| F | 6.493 | 3.901 | 8.904 | 615 | 0 | 0.173 |
| G | 4.309 | 3.433 | 5.385 | 314 | 1 | 0.175 |
| H | 5.229 | 3.672 | 7.470 | 422 | 0 | 0.491 |
| N0 | 5.467 | 3.960 | 6.977 | 422 | 0 | — |
| N | 6.809 | 4.554 | 8.897 | 422 | 1 displacement | — |

The [SM6 material statistics](../../../GirlSavior/Tests/ProceduralObjects/Results/WallLab17/ShaderStats.json) report a representative static instruction count. A loop has the same compiled body at several iteration counts. Unreal's graph estimate misses the custom HLSL texture calls. The table counts the explicit map reads in the surface code, excluding engine operations. N samples displacement outside the ordinary pixel path. The shared tile takes roughly 343 KiB in cooked asset files including mip data.

The procedural wall has 4,392 triangles, 8,784 vertices and 1,388,416 bytes of installed CPU buffers. H has 10,312 triangles, 11,744 vertices and 1,912,824 bytes. The local subdivision adds broad bumps but keeps stone edges fixed. Its cost and small silhouette benefit make it unattractive at this scale. A–G run the same mesh code. Their generation time variation is a control for noise.

## Warm material comparison

The [additional run](../../../GirlSavior/Tests/ProceduralObjects/Results/WallLab17/Paired.json) changes just the material on one installed procedural wall. All seven materials were held in memory. Discard a complete warm-up pass, then run A–G in order A G B C D E F and its reverse. Measure 180 frames after 90 settling frames for each view in both passes. These 10,080 additional samples exclude the distinct geometry paths H and Nanite.

| Whole-scene GPU ms | Forward | Reverse | Mean |
| --- | ---: | ---: | ---: |
| A | 3.934 | 3.721 | 3.827 |
| B | 4.520 | 3.876 | 4.198 |
| C | 4.151 | 4.264 | 4.208 |
| D | 3.989 | 3.869 | 3.929 |
| E | 4.159 | 4.272 | 4.215 |
| F | 4.440 | 3.873 | 4.156 |
| G | 4.036 | 3.547 | 3.791 |

G led the separate launches and was close to A after warm-up. The direction of the A–G difference reversed between passes. Treat G as a candidate for a target-hardware test. Keep A for now. C–E do not show a reliable ordering by iteration count. All three cost more on average than G in both series. No visible benefit at play distance justified adopting the 32-step search. Use F only where its second pattern serves a specific visual need.

## Visual evidence

The [motion study](../../../GirlSavior/Tests/ProceduralObjects/WallLab17/Lab/Source/Lab/Measure.cpp) uses the same scene and cooked content. Each of ten variants has 72 separate 1280 × 720 frames. The first half moves the light and the second moves the camera to a grazing angle. The viewer plays them at 24 frames per second with synchronized scrubbing. Use the original 1440p PNGs for pixel comparisons. JPEG compression and the lower motion resolution limit conclusions about fine shimmer. The specialist found a short missing shadow under the N0 frieze on the first frame and persistent irregular edge shading on N at the end of the sequence. No obvious jumps appeared in the sampled A, G and E frames.

Use the [interactive comparison](../../../GirlSavior/Tests/ProceduralObjects/Results/WallLab17/Compare.html) or the [measurements](../../../GirlSavior/Tests/ProceduralObjects/Results/WallLab17/Results.json). The [pixel comparison](../../../GirlSavior/Tests/ProceduralObjects/Results/WallLab17/PixelDeltas.json) reports mean absolute 8-bit RGB difference and the percentage of pixels with at least one channel differing by more than five levels. At gameplay distance, 0.002% of pixels cross this threshold between C and E. At grazing incidence the figure is 0.027%. This describes the chosen shallow relief. It does not predict quality on a deeper carving. The second layer on F changes broad tone and dirt distribution. The bright centre of the Torch can hide fine differences.

N0 and N use the same [static wall conversion](../../../GirlSavior/Tests/ProceduralObjects/WallLab17/Lab/Source/Lab/Lab.cpp), with 4,392 Nanite resource triangles before dynamic subdivision. N enables [Nanite tessellation](../../../GirlSavior/Tests/ProceduralObjects/WallLab17/Nanite.py) and samples tile alpha with 2.4 cm magnitude and 0.5 centre. Its [grazing view](../../../GirlSavior/Tests/ProceduralObjects/Results/WallLab17/Images/N-3.png) shows wavy moulding edges and thin slits compared with [N0](../../../GirlSavior/Tests/ProceduralObjects/Results/WallLab17/Images/N0-3.png). Protect edges and check displacement continuity before any production trial. The static control also differs from A around recesses and shadows. Compare N to N0. Their whole-process VRAM readings were both about 3,273 MiB, versus roughly 2,320 MiB for the procedural path. This does not imply a per-wall allocation of that size.

## Reproduction and limits

Evidence root `GirlSavior/Tests/ProceduralObjects/Results/WallLab17/`. The standalone Lab module uses a copy of the project packaging script. Build LabEditor, run [Make](../../../GirlSavior/Tests/ProceduralObjects/WallLab17/Make.py), [Nanite](../../../GirlSavior/Tests/ProceduralObjects/WallLab17/Nanite.py) and [Stats](../../../GirlSavior/Tests/ProceduralObjects/WallLab17/Stats.py) through [Editor.ps1](../../../GirlSavior/Tests/ProceduralObjects/WallLab17/Editor.ps1) with separate labels, then run `Lab/Build/Package.ps1 -Configuration Development -OutputRoot <fresh directory>` and [Run.ps1](../../../GirlSavior/Tests/ProceduralObjects/WallLab17/Run.ps1) with a fresh series name. Use -Photo separately. The [first authoring log](../../../GirlSavior/Tests/ProceduralObjects/Results/WallLab17/Make1.log) shows transient missing texture pins during graph assembly. [Fresh readback](../../../GirlSavior/Tests/ProceduralObjects/Results/WallLab17/Stats1.log) checked actual texture inputs and compiled materials. The [Win64 cook](../../../GirlSavior/Tests/ProceduralObjects/Results/WallLab17/Win1.log) completed with a filesystem cache warning. The photo fixture logged missing Enhanced Input mappings for the empty map. Cameras and light were driven directly. The measured runs set the input classes and checked for errors.

The [raw summaries](../../../GirlSavior/Tests/ProceduralObjects/Results/WallLab17/Results.json), [CSV export](../../../GirlSavior/Tests/ProceduralObjects/Results/WallLab17/Measurements.csv) and [viewer archive](../../../GirlSavior/Tests/ProceduralObjects/Results/WallLab17/WallLab.zip) are local evidence. No project material was replaced. Measurements apply to this GPU and one side in isolation. Check representative rooms, combat, camera cuts, repeat patterns and the [target GPUs](../../OpenItems/GS-043-GraphicsPerformanceBudget.md) before adoption.
