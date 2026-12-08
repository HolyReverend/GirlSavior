# Current project architecture

GirlSavior targets Unreal Engine 5.9 Preview (Epic Games Launcher, verified build 5.9.0 CL 60738873). The single Runtime module is `GirlSavior`. `Config/DefaultEngine.ini` opens `/Game/Maps/MainMenu` for play and `/Game/Maps/Demo` for editor startup.

| Need | Read |
| --- | --- |
| Maps, Blueprint setup and saved asset wiring | [Entry points and assets](Architecture/EntryPoints.md) |
| Native files and the systems they own | [Native code map](Architecture/CodeMap.md) |
| Shared input, combat, camera and presentation contracts | [Combat and presentation](Architecture/CombatAndPresentation.md) |
| Camp, travel, save, quests, progression and expedition state contracts | [Campaign and expeditions](Architecture/CampaignAndExpeditions.md) |

## Working requirements

- Use MSVC 14.50.35723 or later in the 14.50 series for the Win64 build. UE 5.9 Preview rejects MSVC 14.51. Visual Studio 2026 lists the compatible compiler under **Individual components** as **MSVC Build Tools v14.50 for x64/x86**.
- The Game and Editor targets both use build settings V8. The installed engine checks the Editor target receipt during interactive startup. After an engine update, rebuild the Editor target so the project module build ID matches the installed editor. The Editor target includes the project automation tests.
- The descriptor enables GeometryProcessing for runtime room geometry. The editor uses Epic's ModelContextProtocol with the Editor toolset, which includes built-in editor Python, plus Blueprint, Automation Test, and Console toolsets. Read the [Unreal MCP guide](../../Codex/UnrealMCP.md) for live editor work and confirm project identity first.

For feature-specific plans, mechanics and acceptance, use the [documentation index](../README.md).
