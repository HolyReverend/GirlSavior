# Expedition chest and mesh API notes

Use the [concept](../../../../Arts/Visions/Abyss/Props/ExpeditionChest-Prop-v1.png), [reward table](../../../../Docs/GameDesign/Mechanics/Progression/UpgradeLoot.md#сундуки-и-награды-за-цели) and [cache implementation](../../../../GirlSavior/Source/GirlSavior/Expeditions/Loot/GirlSaviorLootCache.cpp). Recheck current values before reuse.

## Reconstruct the trial

The UE 5.9 ChestLab experiment used a roughly 100 cm wide, 65 cm deep case. The floor and four walls belong to the actor root. The lid is 65 cm deep with its center 32.5 cm forward of the hinge. The hinge is at (-32.5, 0, 42) cm in actor space. Putting the lid center at the origin of the hinge would rotate it through the case. Attach bands, the clasp and both painted chevrons to the lid. Keep the corner guards and handles on the body.

Build each plank from four rings. Inset the bottom and top outlines, offset the two full-size rings inward along Z by the bevel width, clip all four corners, then connect successive rings and triangulate the caps. For a rivet use two concentric rings and a triangle fan. Avoid zero-area quads at the tip. Use hard normals at plank edges. For production replace the trial's narrow grain strips and flat color tints with material variation. Do not copy its blanket hiding of static meshes into a shared actor.

The original actor animates to 105 degrees in 0.25 seconds. Test closed, halfway, fully open, and restored open. In Resource Gathering, distinguish the second marked cache and the final reward from the early supply box. Verify the correct definition and route-local ID before replacing presentation. Check that the first cache still counts, the second completes the objective exactly once and the optional final cache keeps its own award rules.

The first studio capture clipped the open lid and underexposed the wood. Frame the union of closed and open bounds with margin, lock exposure and compare both poses under one light rig. Changing studio light does not validate the Torch. The trial confirmed two map replacements and a separately animated preview. Its 23 passing loot and gathering tests did not exercise the generated visual during player interaction. The temporary generator and Saved outputs are optional historical evidence.

## Translate geometry to Unreal

[Three.js BufferGeometry](https://threejs.org/docs/pages/BufferGeometry.html) stores attributes and optional indices. [Epic CreateMeshSection](https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/ProceduralMeshComponent/UProceduralMeshComponent/CreateMeshSection) accepts positions, triangle indices, optional per-vertex attributes and a collision flag. Check the installed ProceduralMeshComponent.h overloads. Convert units, up axis and handedness explicitly when porting. Verify one outward-facing triangle with backface culling before replicating it.

For a planar quad with four new vertices, let i be the previous vertex count. Append triangles (i,i+1,i+2) and (i,i+2,i+3), reversing each if the visible side is wrong. Match normals to the intended exterior. Duplicate vertices across hard edges and UV seams. Test finite values, index range, triangle count divisible by three, nonzero area, and either zero or one entry per vertex for each optional attribute. Generate tangents consistent with UVs for normal mapping.

Example C++ submission for an FColor buffer in a module with ProceduralMeshComponent available. Pass a validated `UMaterialInstance* SurfaceInstance` from the [instance binding workflow](abyss-objects.md#material-bindings). Check the assigned slot before showing the replacement.

~~~cpp
Mesh.CreateMeshSection(SectionIndex, PositionsCm, TriangleIndices, Normals,
    UV0, VertexColors, Tangents, false);
Mesh.SetMaterial(SectionIndex, SurfaceInstance);
~~~

Here Mesh is a UProceduralMeshComponent reference. The last argument skips triangle collision. Set the component collision and navigation policies separately. Use UpdateMeshSection for compatible unchanged topology. Recreate sections for changed indices. Check linear versus sRGB conversion before using vertex colors as masks.

[Geometry Scripting](https://dev.epicgames.com/documentation/en-us/unreal-engine/geometry-scripting-users-guide-in-unreal-engine) offers mesh operations on UDynamicMesh. GeneratedDynamicMeshActor rebuild events are editor-only. [Instanced Static Mesh components](https://dev.epicgames.com/documentation/en-us/unreal-engine/instanced-static-mesh-component-in-unreal-engine) share a static mesh and component settings among copies. They suit repeated identical details, subject to profiling.
