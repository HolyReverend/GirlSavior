# Mesh buffers and Unreal API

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
