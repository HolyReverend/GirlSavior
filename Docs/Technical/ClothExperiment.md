# Procedural cloth study · 17 December 2026

Compare seven motion paths and six surface treatments on a curtain, sail shelter, flag, tablecloth and mannequin cape. Keep the work isolated under `GirlSavior/Saved/ClothLab17/`. No change to production gameplay, content, assets or settings. The starting revision was `f44394e4303693014550d2ad4b83008e38a4b812` with unrelated local changes to the game and technical records.

## Evidence and scope

Open the [local comparison](../../GirlSavior/Tests/ProceduralObjects/Results/ClothLab17/Compare.html) or extract the [offline package](../../GirlSavior/Tests/ProceduralObjects/Results/ClothLab17/ClothLab.zip) before opening Compare.html. Local results live in the ignored Results folder. The source and staging instructions are in [ProceduralObjects](../../GirlSavior/Tests/ProceduralObjects/README.md). Preserve them before cleaning the lab. [Summary](../../GirlSavior/Tests/ProceduralObjects/Results/ClothLab17/Measurements.csv) · [Frame samples](../../GirlSavior/Tests/ProceduralObjects/Results/ClothLab17/Samples.csv).

The studio isolates a single procedural panel assembly with rigid supports, three lights, locked exposure and a fixed camera per object. A and M0 adapt the [gallery curtain](../../GirlSavior/Source/GirlSavior/Expeditions/Puzzles/Presentation/GalleryCurtain.cpp) and [velvet formula](../../GirlSavior/Tests/GalleryVelvet.ush) to a common mesh and trim. They do not measure the production gallery. The cape uses a stationary mannequin. No collision against a moving body, room interactions or full cloth physics are modeled.

| Motion with M1 appearance | Evaluated work |
| --- | --- |
| A | Simple CPU waves and folds. The tablecloth is stationary but still rebuilds. |
| B | Object-specific CPU drape, changing folds and edge motion. |
| C / D | Masked vertex displacement in the material, with extra gusts in D. The curtain still updates its opening on CPU. The other four objects keep their initial mesh. Surface normals do not follow the additional wind deformation. |
| E | CPU spring response plus D at 32% amplitude. |
| F | B plus a guided Verlet grid at every fourth vertex in each direction, four substeps per 1/24 s and length constraints. |
| G | F sampled into two half-float RGBA textures for offsets and normals. Runtime baking includes two warm cycles and one recorded cycle. Vertex tint stays fixed. |

All six material tests animate with B. M0 uses gallery velvet, M1 approximates fuzz, M2 uses Cloth shading, M3 uses a glossy anisotropic setup, M4 combines a 256² woven tile with procedural wrinkles, M5 uses Two Sided Foliage transmission. The shader changes include different roughness and color responses. Treat each as a complete look. B and M1 repeat the same setup as a control. The experiment covers 13 configurations on each object, without testing every motion and material combination.

## Capture and measurement

Win64 Development, UE 5.9, DX12 SM6, RTX 5080, Ryzen 7 9700X. The lab uses 100% screen percentage, GI and reflection quality level 1, uncapped rendering, VSync and dynamic resolution off. Still pairs use 1920 × 1080 at the same frozen phase, 0.375 s, after settling temporal history. The second view lowers the key and raises the warm backlight. Motion uses 72 rendered frames per three-second cycle at 960 × 540. The simulation advances 1/24 s per rendered frame independently of wall time.

Use the direct CPU timing for geometry cost. It includes shape evaluation, normal and tangent work and submitting mesh or primitive data, excluding subsequent render-thread work. Frame intervals and GPU timings cover the entire scene and overlap. Initialization excludes asset load and asynchronous GPU work. Mesh bytes cover allocated procedural vertex and index arrays only. Process RAM includes cached resources. VAT bytes are the two raw payloads before alignment. Shader statistics are editor estimates for the material instances.

## Results

Two passes reversed both object and variant order. Each object ran in its own process with 144 warm-up and 144 measured frames per variant per pass, yielding 18,720 measured frames without capture. The viewer pools both passes for each object. Below, each column is the median of the five object medians in milliseconds. The last column isolates the curtain.

| Variant | Frame | GPU | CPU update | Setup | Curtain CPU |
| --- | ---: | ---: | ---: | ---: | ---: |
| A | 4.559 | 3.327 | 0.1386 | 0.534 | 0.2259 |
| B | 4.530 | 3.361 | 0.1634 | 0.509 | 0.2369 |
| C | 4.324 | 3.100 | 0.0019 | 0.451 | 0.2523 |
| D | 4.240 | 3.099 | 0.0019 | 0.427 | 0.2426 |
| E | 4.369 | 3.243 | 0.1658 | 0.533 | 0.2498 |
| F | 4.166 | 3.227 | 0.3003 | 0.547 | 0.4208 |
| G | 3.825 | 2.972 | 0.0015 | 54.515 | 0.0020 |

The curtain uses 2,706 vertices, 5,120 triangles and 475,032 allocated mesh bytes. Each other study uses 2,337 vertices, 4,480 triangles and 413,632 bytes. G adds 3,117,312 bytes on the curtain or 2,692,224 on another object. Bake or cache reusable cycles outside the interactive path. Generating one during play took 43.8–77.7 ms across object medians.

M0–M5 GPU medians were 3.229, 3.223, 3.252, 3.275, 3.241 and 3.314 ms. The repeated B/M1 control differed by up to 0.797 ms in frame interval and 0.164 ms in GPU time per object. Across 65 cases the median absolute difference between passes was 0.116 ms for the frame interval. No reliable material speed ranking follows. Measure representative room densities before budgeting. CPU submission savings for C/D on fixed anchors and G across all five were much larger than CPU control differences.

## Findings from the second capture

The first capture clipped highlights and showed horizontal streaks in G. Lower exposure, split the texture column into high and low UV components, sample normals per vertex and interpolate them across each triangle. Sampling a flattened vertex stream at interpolated pixel UVs crossed unrelated vertices. Recheck both the broad curtain and the four-corner canopy against F at matched phases. The recapture resolved the streaks. Small F/G shading differences remain.

Use C as the first canopy candidate. D produces a moving dark pinch. M1 preserves the velvet folds, M2 softens them and M3 produces narrow white highlights. M4 exaggerates regular ridges across the canopy. M5 can wash out the trim under backlighting. Reserve it for thin fabric. Recheck all candidates at gameplay scale under the Abyss torch before choosing a shared production material.

Fast-moving hems left a temporal trail in the first motion capture. The viewer uses FXAA for motion only, keeping the stills and timed runs on the original project preset. Verify motion vectors and temporal accumulation separately before integration.
