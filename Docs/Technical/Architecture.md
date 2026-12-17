# Current project architecture

[Current expedition entry points and data ownership](SeamlessExpeditions/Refactor.md#live-path) · [Seven mission assets](Architecture/EntryPoints.md#table-catalogs)

[Step 54](SeamlessExpeditions/Execution.md) introduced epoch 1 and a reversible test passage. [Step 55](SeamlessExpeditions/Execution55.md) adds campaign visits, suspended runs and receipts. [Step 59](SeamlessExpeditions/Execution59.md) routes New Game and Continue from the main menu into the shared Camp world. [Step 60](SeamlessExpeditions/Execution60.md) connects seven physical entrances and two alternate modes to the same visit and return flow. The former Table travel loop remains available to isolated Development fixtures. [Step 61](SeamlessExpeditions/Execution61.md) ties the physical opening to the admission checks and leaf clearance. The transition subsystem owns the player visibility mask, local audio and per-visit measurement. [Step 62](SeamlessExpeditions/Execution62.md) keeps the persistent navigation volume aligned to projected routes and validates repeated visits and interrupted writes.

GirlSavior targets Unreal Engine 5.9 Release (Epic Games Launcher, build 5.9.0 CL 61469031). The single Runtime module is `GirlSavior`. `Config/DefaultEngine.ini` opens `/Game/Maps/MainMenu` for play and `/Game/Maps/Demo` for editor startup. [Release verification](Unreal59ReleaseVerification.md)

| Need | Read |
| --- | --- |
| Maps, Blueprint setup and saved asset wiring | [Entry points and assets](Architecture/EntryPoints.md) |
| Native files and the systems they own | [Native code map](Architecture/CodeMap.md) |
| Shared input, combat, camera and presentation contracts | [Combat and presentation](Architecture/CombatAndPresentation.md) |
| Camp, travel, save, quests, progression and expedition state contracts | [Campaign and expeditions](Architecture/CampaignAndExpeditions.md) |

## Working requirements

- Use MSVC 14.50 for the Win64 build. The Release Editor build selected 14.50.35739 and Windows SDK 10.0.26100.0. Visual Studio 2026 lists the compiler under **Individual components** as **MSVC Build Tools v14.50 for x64/x86**.
- The Game and Editor targets both use build settings V8. The installed engine checks the Editor target receipt during interactive startup. After an engine update, rebuild the Editor target so the project module build ID matches the installed editor. The Editor target includes the project automation tests.
- The descriptor enables GeometryProcessing for runtime room geometry and ProceduralMeshComponent for [Deep Masonry](Architecture/EntryPoints.md#generated-stone-walls). The editor uses Epic's ModelContextProtocol with the Editor toolset, which includes built-in editor Python, plus Blueprint, Automation Test, and Console toolsets. Read the [Unreal MCP guide](../../Codex/UnrealMCP.md) for live editor work and confirm project identity first.

For feature-specific plans, mechanics and acceptance, use the [documentation index](../README.md).
