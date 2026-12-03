# GirlSavior Blender pipeline

## Open and verify the project

Use Blender 5.3 for GirlSavior. On the project desktop, use `C:\Program Files\Blender Foundation\Blender 5.3\blender.exe`. Set `BLENDER_EXE` to that executable before calling `blender-core/scripts/run_in_blender.py`. On other machines, find the equivalent executable and check `--version`. The generic launcher also looks on PATH, where an older Blender can take precedence.

When launching Blender from a script on Windows, set the process working directory to the repository root. Open the Blender Project separately. Windows can block a rename or move while the process uses the Blender Project folder as its working directory.

Open [Assets/Blender](../Assets/Blender/) through **File → Project → Open**, or open an existing source scene below that directory. Blender loads the project from [project.toml](../Assets/Blender/.blender_project/project.toml). Before edits in a live session, call `get_addon_status` and `get_scene_info`. Read `bpy.app.version_string`, `bpy.data.project.root_path`, and `bpy.data.filepath` through MCP. Confirm Blender 5.3, the expected checkout and the intended scene. For a new asset, start with an empty file in the project and save it under the agreed source path. Repeat the identity check after changing windows or loading files. A successful socket connection only identifies the listener.

### Local MCP setup

The desktop uses one Codex server entry, `mcp_servers.blender`, pinned to MCP for Blender 2.4.1 with the add-on bundled in that release. The server uses the absolute path to the existing `uvx.exe`, Python 3.11 and its warmed offline cache. The add-on listens on `127.0.0.1:9876` and starts automatically with the Blender 5.3 UI. Keep remote connections and telemetry off. The existing Codex safe mode can reject file operations and some Python patterns. Run file-heavy helpers from the pinned Blender CLI.

When updating MCP, warm the pinned version in the configured cache, then run `uvx --python 3.11 mcp-for-blender@<version> install-addon --addons-dir "<Blender 5.3 user scripts/addons>"`. Set `PYTHONIOENCODING=utf-8` in Windows shells that use a legacy code page. Enable the add-on in the 5.3 profile and restart Blender and Codex after changing the server pin. If the scene fails to connect, check which Blender owns port 9876 and check **3D View → N → MCP for Blender**. Match the client and add-on versions and repeat the identity check. The 5.2 installation is available for fallback. Its old MCP module and preferences snapshot are in the local MCP tools backup directory. Stop the 5.3 listener before restoring a matching add-on to 5.2. [Upstream Codex and add-on setup](https://github.com/ahujasid/mcp-for-blender#codex)

## Source files and library

Register new game assets and update handoff candidates in the [Blender asset register](../Assets/Blender/AssetRegister.md) as part of saving them. Record the status for the specific source revision.

| Location under `Assets/Blender/` | Use |
| --- | --- |
| `Characters/<Name>/`, `Enemies/<Name>/` | Editable mesh, textures, rig and optional animation sources per subject. |
| `Props/<Name>/`, `Environment/<Kit>/` | Editable prop sources and modular kits. Create these directories when their first asset is made. |
| `Library/` | Shared source scenes with approved reusable assets marked as assets. Choose the matching [Asset Browser catalog](../Assets/Blender/Library/blender_assets.cats.txt). |
| `Exports/` | Local exchange files for Unreal. Rebuild them from source as needed. |

`GirlSavior Shared` is a project-only library at `{project_root}/Library`. It defaults to Pack when bringing library assets into a scene. Use Link for deliberately shared data and verify the source path from another checkout. Keep reusable textures and linked libraries portable. Use `{project_root}/{exports}` in fields that support Path Templates. Blender 5.3 expands template variables in one pass, so combine them in the field and keep each variable value literal. In Python, build export paths from the verified project root or use `//` when you intend paths relative to the saved scene. Blender's default OpenColorIO configuration is used for project previews. Add-ons are configured in each workstation's Blender profile. Track source `.blend` files through Git LFS. [Blender Projects](https://docs.blender.org/manual/en/5.3/projects/introduction.html) · [Project asset libraries](https://docs.blender.org/manual/en/5.3/projects/project_asset_libraries.html) · [Project variables](https://docs.blender.org/manual/en/5.3/projects/project_variables.html)

## Game-ready modeling

### Match the reference

Before detailing a model from references, capture a side-by-side comparison of the blockout in matched views at the same scale. Use orthographic views for a turnaround sheet. Record key proportions, silhouette landmarks, and visible asymmetry. Mark dimensions inferred from incomplete views. For the expedition hero, compare all four T-pose views and verify the bag on the left hip and the strap over the right shoulder. After retopology, compare the result in the same views and check silhouette and material readability from the gameplay camera with the base Torch. [Hero references](../Docs/GameDesign/Hero.md#референсы-для-моделирования) · [Art direction checks](../Docs/OpenItems/GS-009-ArtDirection.md) · [Reference comparison method](https://github.com/majidmanzarpour/blender-game-skills)

When a garment wraps around a limb, paint continuous details such as seams and laces in its UV layout. Blending projections from separate turnaround views can stretch the same detail around the side or repeat it on the inner leg. Inspect the front, back and both sides of the textured mesh under the same light, including a bent pose.

Where hair or hardware hides fabric in a drawing, use a clean fabric sample or paint the underlying surface in UV space. Check an oblique close-up after baking. It reveals stretched paint beside a clasp or under a lock of hair that a matched front view can conceal.

When transferring a drawn face onto a modeled head, keep fringe and cheek locks out of the skin texture if separate geometry represents them. Align the eye pair, nose, mouth and chin against one frontal centerline. Review a straight-on render and opposite three-quarter views at the same camera height to catch duplicated contours and features that drift around the cheeks.

At cuffs surrounding visible skin, model a turned inner wall and keep the opening clear along the limb axis. For both arms, intersect the evaluated cloth and forearm triangles, cast a ray down the opening and measure radial clearance around the rim. A capped tube can pass the radial check while its end face still cuts through the arm. For a rigged sleeve, repeat the triangle and opening checks in the moving cuff coordinate frame and sample between key poses. Include the hidden forearm cap and the full inner wall of the sleeve. The cuff rim can clear the skin while a fold farther up the elbow cuts through it. For folded garments with continuous trim, compare textured front and rear views immediately before and after baking. Separate the outer and lining UV panels if a planar projection places folds over one another.

### Check the low-poly mesh

Keep the source mesh. Use the [project retopology skill](../.agents/skills/blender-retopology-uv/SKILL.md) and choose a method for the asset. Lay out loops around deforming joints by hand for the final character mesh. Inspect the wireframe and UV seams after simplification. When the rig is in scope, check the most demanding gameplay poses for joint volume and intersections with clothes or attachments.

When reducing a mesh painted with a per-face atlas, verify the new face corners still sample the intended islands. A hand can keep its silhouette while its fingers pick up unrelated colors. Compare close-up renders and UV overlap against the source. If an edge removal joins separate paint patches, preserve that edge or bake the source color into a new low-poly UV layout.

Record the asset's agreed triangle budget, the method and its requested count if different, and the measured triangle count of the evaluated export mesh. Include modifiers and instances that contribute geometry. QuadriFlow treats the requested count as a target. If a candidate misses the budget, adjust the mesh or try a method that fits the asset, then remeasure and repeat the silhouette, topology, and UV checks. Carry the mesh forward once both the budget and those checks pass. Record any unmet criteria for the next pass.

### Verify the first prop or module

Before making a family of variants, verify one representative prop or module. Identify the reusable parts, finished asset, and any separate layout used to place it. Check the source scale, pivot, materials, and triangle budget. Compare the representative from the gameplay camera and an oblique view under consistent lighting. Reopen its source file and check that textures and linked dependencies resolve. For modular rooms, check two neighboring modules against the blockout dimensions, including grid, opening, seam, and collision. [Room connection checks](../Docs/OpenItems/GS-035-ExpeditionRoomConnections.md) · [Prop review method](https://github.com/Ormusn2o/arpg-prop-authoring)

## Unreal handoff

Use the [Blender skill guide](BlenderSkills.md#rigging-animation-and-delivery) to select the helpers.

- Blender 5.3 ships with Rigify for authoring rigs. Keep control bones separate from the deform bones exported to Unreal. Check root, hierarchy, rest pose, socket bones and skin weights in stressed poses.
- In a scratch copy, select the exact rig, Action, populated Action slot, frame rate and root-motion intent. Set the scene's start and end to the clip range before baking and exporting one named clip at a time. The active-action FBX preset can otherwise bake the whole scene range. Check the imported duration, first and last poses, foot contacts and root motion on the intended Unreal Skeleton.
- Verify the static mesh or deform armature export set, including any children the helper adds. For mesh-only FBX use `--no-anim` and verify zero takes. After import, check size in Unreal centimeters, orientation, materials, and collision or skeleton. [Unreal naming and paths](ProjectLayout.md)

Use FBX as the starting format for the skeletal mesh and animation. A Blender 5.3 smoke test imported a 100 cm prop, a weighted two-bone mesh and a 0.5 second clip in a temporary UE 5.9 project. Before shipping the first real asset, validate a representative prop and humanoid through GirlSavior's importer. Record the chosen importer settings after checking reimport, in-game scale, a pose or clip on the expected skeleton, and socket placement if the asset uses sockets. Use the project's existing skeleton when its bone names and hierarchy fit the mesh. Use the IK Retargeter when proportions or bone layout require a separate skeleton. [Epic skeletal FBX](https://dev.epicgames.com/documentation/en-us/unreal-engine/fbx-skeletal-mesh-pipeline-in-unreal-engine) · [Epic animation FBX](https://dev.epicgames.com/documentation/unreal-engine/fbx-animation-pipeline-in-unreal-engine?lang=en-US) · [Epic IK Retargeter](https://dev.epicgames.com/documentation/en-us/unreal-engine/ik-rig-animation-retargeting-in-unreal-engine)
