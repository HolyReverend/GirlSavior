# Unreal MCP

GirlSavior uses Epic's Unreal MCP in the Unreal Engine 5.9 Editor. The project explicitly enables `ModelContextProtocol`, `EditorToolset`, `BlueprintToolsets`, and `AutomationTestToolset` for the Editor target. The built-in `PythonScriptingTools` comes from `EditorToolset`. Its dependency on `ToolsetRegistry` brings in `PythonScriptPlugin` and the engine's bundled Python 3.13 for Editor. [Project descriptor](../GirlSavior/GirlSavior.uproject)

The project explicitly disables `AllToolsets`. An installed plugin, a registered toolset, and a working tool in the current editor are separate checks. If a task needs an unavailable optional toolset, identify its plugin and dependencies, and use the smallest applicable Editor setup. Verify any change to the catalog in that session. [UE 5.9 release notes](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-9-release-notes)

## Connect Codex

1. Open `GirlSavior.uproject` through Windows and let Unreal finish loading Demo. The project starts its MCP server on the local port `18059`. [Editor settings](../GirlSavior/Config/DefaultEditorPerProjectUserSettings.ini)
2. Open Codex at the trusted `GirlSaviorProject` root. Use this entry in the root `.codex/config.toml` and reload Codex after changing it.

   ```toml
   [mcp_servers.unreal-mcp]
   url = "http://127.0.0.1:18059/mcp"
   startup_timeout_sec = 15
   tool_timeout_sec = 120
   ```

3. Use the workspace connection to the assigned editor. If a Codex chat still shows the previous PinWright tools or was started with the editor closed, open a fresh connection after the editor starts. An agent launched through Unreal Assistant's in-editor Codex or ACP integration should read the repository's [AGENTS.md](../AGENTS.md) from the parent of the Unreal project directory and follow the same editor ownership. `MCPClientToolset` serves connections initiated by Unreal to external MCP servers. [Epic's connection guide](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor#set-up-unreal-mcp)

## Discover tools and verify the editor

- Match the live editor before dispatching project operations. MCP initialization metadata under `com.epicgames.unrealengine/instance` includes `projectFile`, `engineChangelist`, and `processId`. If the client hides it, verify the project's editor process and MCP startup log locally. For a read-only check, dispatch `EditorToolset.LevelToolset.GetCurrentLevel`. The Demo package is `/Game/Maps/Demo`.
- Start with `list_toolsets`. Use `describe_toolsets` with `toolset_names` to inspect the relevant groups, then `describe_tools` with their full `Toolset.Tool` names in `tool_names` for exact schemas. Dispatch via `call_tool` with `toolset_name`, `tool_name`, and `arguments` using the active catalog. A proxy adapter can advertise a different discovery surface. Follow the active client's schema.
- When writing a direct MCP client, handle the response content type. UE 5.9 can stream `tools/call` progress as SSE when the client accepts `text/event-stream` and sends a progress token. Use the final tool response for the result. [Epic's upgrade notes](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-9-release-notes#upgrade-notes)
- Read the Codex workflow skills under `.agents/skills/` as directed by the project guide. For engine skills advertised by the editor, use `ToolsetRegistry.AgentSkillToolset.ListSkills` and retrieve relevant entries with `GetSkills`. Unreal discovers static Markdown skills under `GirlSavior/Skills/` beside the `.uproject`, under enabled plugins' `Skills/` folders and under engine search roots such as `Engine/Extras/AgentTools/Skills/`. The Codex role profiles under `.codex/agents/` assign responsibilities for the Codex session. [Epic's guide to Agent Skills](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor)

The stock Release startup on CL 61469031 registered the UMG editor and debugger subsystems. The separate Release QA session verified level readback, editor Python, Automation, PIE and the `Engine.ConsoleSubsystem` and `Engine.LogSubsystem` schemas. It used `-EnablePlugins=SlateInspectorToolset,SceneCaptureToolset` as a session opt-in for the rendered checks. For an optional plugin such as `InputToolset`, `NavMeshToolset` or `PerfToolset`, enable only what the assigned session needs and confirm it with a focused read before depending on it. [Release verification](../Docs/Technical/Unreal59ReleaseVerification.md#editor-build-and-headless-automation)

## Choose the execution method

| Task | Route |
| --- | --- |
| Inspect a level, actor, or asset, edit a Blueprint, collect logs, or run a test | Use the focused MCP tool when it covers the operation. Check the returned status and read back the affected state. |
| Diagnose a widget, focus, camera or input in PIE | Use the [rendered PIE route](#verify-a-rendered-pie-flow). Inspect the visible state before using input or focus tools. |
| Inspect input bindings, navigation, or a supported asset | Discover the task-specific toolset for inspection or authoring. Confirm saved references with the owning validator, and confirm movement, input or other runtime behavior in the normal flow. |
| Investigate frame time or a hitch | Use the [profiling route](#profile-a-running-session). |
| Filter a large result, apply the same edit to a known set of assets, or use an editor API without a suitable focused tool | Use a short `PythonScriptingTools.execute_python` script. Compose existing tools inside it with `await call_tool(full_name, **arguments)` when useful. Return only the fields needed for verification. |
| Repeat a stable operation across tasks | Reuse the project's existing scripts. Consider an Editor-only toolset when a recurring operation needs a shared input and result schema. Keep reusable instructions in the project workflow guide or the skill store used by the intended agents. [Epic's Python and toolset guide](https://dev.epicgames.com/documentation/unreal-engine/using-python-with-ai-agents-in-unreal-engine) |

### Run editor Python through MCP

1. Discover `editor_toolset.toolsets.python_scripting.PythonScriptingTools` and call its `read_me` once per conversation before running Python. Use `search_symbols` to find APIs and registered tools in the running editor and `get_symbol` to verify signatures and return fields. The captured Release catalog on CL 61469031 exposes these three tools and `execute_python`. Discover optional helpers such as `grep_stubs` before using them.
2. Pass Python source in `arguments.script.content` with `arguments.script.language` set to `Python`. Place imports at module level and avoid wildcard imports. Each call has a fresh namespace with `unreal` already available. End with a short string, list, or dictionary. `execute_python` returns the final expression as text in `returnValue`, encoding lists and dictionaries as JSON. `print` writes to the editor's `LogPython` category.
3. `execute_python` runs with Execute access in the editor process and has full interpreter access. Keep the script within the requested operation. For bulk edits, read the target paths and current values first, establish a recovery point, then apply changes in small batches. Serialize changes to the same state. After an error or timeout, read back the affected packages before retrying because a batch can stop after applying some edits.

For a read-only smoke check, pass this source to `execute_python` after discovering `EditorToolset.LevelToolset.GetCurrentLevel`. On the Demo map, the result contains `/Game/Maps/Demo`.

```python
await call_tool("EditorToolset.LevelToolset.GetCurrentLevel")
```

## Work in the editor

- Inspect the current actor or asset before making a change. Recheck after each dependent call. For Blueprint graph edits, read back the changed graph or its diff, compile the Blueprint, and save only the approved packages after verification.
- Use `EditorToolset.EditorAppToolset` for `IsPIERunning`, `StartPIE`, and `StopPIE`. Check PIE state before and after the session. Keep edits to an open map outside PIE. For the game's manual controls, use the acceptance steps in the relevant stage document.
- Use `AutomationTestToolset.AutomationTestToolset`. Call `DiscoverTests`, then `ListTests` with the affected prefix or `GirlSavior.` for the whole suite. Pass the matching names to `RunTests` and check the pass, fail, and skip counts in the result or `GetTestResults`.
- For a project probe such as `GirlSavior.TestCamera`, start PIE if required and dispatch the documented command through `Engine.ConsoleSubsystem.RunConsoleCommand`. Read the result through `Engine.LogSubsystem.GetLogEntries` or the probe's result file. A successful console response alone does not establish a probe verdict. End the PIE session you started after the check.
- For an existing Editor Python probe, inspect the script and follow the invocation and timing in the stage document. Verify which world it uses, what it modifies, and how it reports completion. The camera stage documents the live probe and the fixture setup that runs in a project copy. [Camera helpers](../Docs/Technical/Prototype%231/Stage02-GameplayCamera.md#manual-acceptance-route)

### Verify a rendered PIE flow

1. Confirm the editor owner, scenario, isolated save profile when the flow writes progress, and intended viewport size. Use Widget Blueprint tools for asset authoring. Use the active Slate or Widget Finder tools for the rendered tree, focus and hit testing, and Scene Capture when present for visual readback. If those tools are unavailable, observe the assigned rendered window and use a project probe or PIE Python for state readback.
2. Before input or capture, identify the PIE world, player, visible widget and viewport. Reacquire them after level travel or pawn replacement. Record relevant before and after state such as focus, pause, open panel or returned movement.
3. A dispatched key, click, console result or screenshot establishes only its own observation. Check the actual state transition. When a simulated input cannot establish the expected player behavior, use the normal input path in the assigned window. Use a rendered Win64 check when the behavior depends on native window geometry, shipping content or a cold save load. [Release gameplay and display checks](../Docs/Technical/Unreal59ReleaseVerification.md#packaged-gameplay)

### Profile a running session

If the needed tools appear in the live catalog, use Perf tools for an initial check of stats and GPU costs. Unreal Insights MCP is a separate experimental trace analysis interface. Test its availability with a known trace before adopting it. The Launcher install has `UnrealInsights.exe`. The bundled `ue_trace_top.py` requires a `TraceQuery` binary that was absent from the audited install. Use the project's capture protocol for comparable Win64 runs, even when an agent captures or reads the trace. Record the process, trace or export, and run settings that support the finding. [Graphics performance acceptance](../Docs/Technical/GraphicsPerformanceAcceptance.md#capture-protocol) · [Epic's performance tooling](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-9-release-notes#developer-iteration)

## Build and recover

Editor C++ builds use the installed UnrealBuildTool. Close this project's editor before replacing its binaries, finish the build, then reopen the project and confirm a live MCP read.

After updating Unreal, check that each enabled toolset in the project descriptor still has a `.uplugin` in the installed engine. Preview toolsets can disappear in a release even when their generated `Intermediate` folders remain. UE 5.9 Release removed `ConsoleToolset` from the installed build. Verify the replacement command path against the live tool catalog, rebuild the Editor target, and confirm the registered toolsets in the startup log. [UE 5.9 Release verification](../Docs/Technical/Unreal59ReleaseVerification.md)

```powershell
$project = (Resolve-Path 'GirlSavior/GirlSavior.uproject').Path
$build = 'C:/Program Files/Epic Games/UE_5.9/Engine/Build/BatchFiles/Build.bat'
& $build GirlSaviorEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
```

The server can answer initialization and `tools/list` while the editor is still loading. If a tool returns `Not run` because the editor is running a slow task, wait for the task to finish and retry the read-only check.

If the tools are missing, check the MCP startup lines in `GirlSavior/Saved/Logs/GirlSavior.log`, verify the endpoint and editor instance, and reconnect Codex. If only Python is missing, check for `PythonScriptPlugin` initialization and `PythonScriptingTools` registration in that log. After enabling a required plugin, restart the editor. After reloading a Python toolset in the running editor, use `ModelContextProtocol.RefreshTools` and refresh the Codex connection if the catalog is stale. Confirm recovery with a read-only call. [Epic's Unreal MCP guide](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor)

## Automation

For a live editor use the [editor route](#work-in-the-editor). For a closed editor use [RunAutomation.py](../GirlSavior/Tests/RunAutomation.py) from the repository root with Python 3.10+ and the UE 5.9 Editor installed. Choose one command.

```powershell
python -X utf8 GirlSavior/Tests/RunAutomation.py --filter GirlSavior.Expeditions.SlipperyFloor
python -X utf8 GirlSavior/Tests/RunAutomation.py
python -X utf8 GirlSavior/Tests/RunAutomation.py --baseline $previousIndex
```

The default builds the Editor target and runs the project suite with NullRHI. Use `--render` for tests requiring graphics, `--skip-build` only with verified current binaries. The guard stops for any open Unreal Editor. Use one prefix and a trusted passing baseline for the same selection. Each run writes a fresh directory under `GirlSavior/Saved/AutomationRuns`. Keep the summary with its raw evidence. Recheck a recorded run using `--inspect <index.json> --log <Tests.log> --exit-code <actual-code>` and the original filter. This does not launch a new test.

Exit zero means the selected Automation tests passed. Inspect new warning messages, build warnings and startup diagnostics separately. Without a baseline the warning delta is unknown. A baseline comparison ignores changed random RunId values and counts repeated messages. The two historical pre-discovery `LogAutomationTest: Error: Condition failed` lines remain visible separately. Investigate changes against the [recorded example](../Docs/Technical/SlipperyFloor/Execution.md#editor-d-and-win64-development).

Keep scenario-specific checks for packaged play, saves and captures. For example, [RunPassage61](../GirlSavior/Tests/RunPassage61.ps1) checks process exit, the passage marker and applicable capture or soak evidence. Automation alone cannot verify these. [Verification scope](../Docs/Technical/ImplementationRules.md#verification)

Run `python -B GirlSavior/Tests/TestRunAutomation.py` after parser changes. Pair an actual report with a different run's log as a negative control. Equal names and counts can hide mixed evidence, so require a matching editor instance as well.


For a long build, cook or editor log, the installed engine's `Extras/AgentTools/ue_log_digest.py` can group repeated messages and compare with `--baseline`. Open the original log at the reported lines. The digest can exit 1 when a successful process logged an error, so use the exported report and the process outcome for the Automation verdict.

For the archived integration and rollback steps, see the [PinWright record](PinWright.md).
