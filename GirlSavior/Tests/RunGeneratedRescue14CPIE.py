"""Exercise the saved Camp Table route in one disposable editor process."""

import json
import re
import shutil
import time
import traceback
from pathlib import Path

import unreal


def argument(name, default=None):
    match = re.search(rf'(?:^|\s)-{name}=(?:"([^"]*)"|(\S+))', command_line)
    return (match[1] or match[2]) if match else default


command_line = unreal.SystemLibrary.get_command_line()
scenario = argument("GirlSavior14CScenario")
expected_length = int(argument("GirlSavior14CPathLength", "0"))
output = Path(argument("GirlSavior14COutput"))
profile = argument("GirlSaviorWeaponTestProfile")
replay_id = argument("GirlSaviorExpeditionReplay")
log_path = output / "Editor.log"
saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
records = saved / "ExpeditionRoomSelection" / "14C"
marker_pattern = re.compile(r"LogGeneratedExpeditionProbe: Display: GIRLSAVIOR_14C_(PASS|FAIL) (.*)")
run_pattern = re.compile(r"\brun=([0-9a-f]{32})\b", re.I)
camp = "/Game/Maps/TestMaps/CampPrototype"
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
game = unreal.GameplayStatics
result = {"scenario": scenario, "pathExpected": expected_length, "profile": profile,
          "seed": argument("GirlSaviorExpeditionSeed"), "replayId": replay_id,
          "fault": argument("GirlSaviorExpeditionFault"), "savedDirectory": str(saved),
          "nullRHI": bool(re.search(r"(?:^|\s)-NullRHI\b", command_line, re.I)),
          "engine": unreal.SystemLibrary.get_engine_version(),
          "project": unreal.SystemLibrary.get_game_name(), "samples": [], "verified": False}


def snapshot(world):
    controller = game.get_player_controller(world, 0)
    pawn = game.get_player_pawn(world, 0)
    value = {"world": world.get_path_name(), "controller": controller.get_class().get_name() if controller else None,
             "pawn": pawn.get_class().get_name() if pawn else None}
    if controller and hasattr(controller, "get_gameplay_input_available"):
        value["inputAvailable"] = controller.get_gameplay_input_available()
    return value


def observe(world):
    if not world or "UEDPIE" not in world.get_path_name():
        return
    sample = snapshot(world)
    if not result["samples"] or sample != result["samples"][-1]:
        result["samples"].append(sample)


def published_record(run_id):
    primary = records / f"{run_id}.json"
    if not primary.is_file():
        candidate = next((path for path in records.glob("*.json") if path.stem.lower() == run_id.lower()), None)
        assert candidate, f"No exported record for {run_id} under {records}"
        primary = candidate
    result["nativeRecord"] = str(primary)
    shutil.copyfile(primary, output / "Layout.json")
    value = json.loads(primary.read_text(encoding="utf-8-sig"))
    assert value["runId"].lower() == run_id.lower(), value["runId"]
    assert value["authoredFallback"] == (scenario == "Fallback"), value["authoredFallback"]
    layout = value["layout"]
    assert layout["request"]["missionId"] == "Rescue.Liora"
    assert expected_length == 0 or layout["pathLength"] == expected_length
    result["record"] = {"seed": layout["request"]["seed"], "destination": value["destination"],
                        "catalog": value["catalog"], "shape": layout["shapeId"],
                        "path": layout["pathLength"], "placements": len(layout["rooms"]),
                        "entry": value["entryRoomId"], "fallbackReason": value["fallbackReason"]}
    if replay_id:
        original = json.loads((output / "ReplayInput.json").read_text(encoding="utf-8-sig"))
        assert original.pop("runId").lower() == replay_id.lower()
        assert value["runId"].lower() != replay_id.lower(), "Replay reused the source run identity"
        value.pop("runId")
        differences = sorted(key for key in original.keys() | value.keys() if original.get(key) != value.get(key))
        result["replayDifferingFields"] = differences
        assert not differences, f"Replay differs outside RunId in {differences}"


def run():
    assert scenario in ("Generated", "Fallback", "Reject", "Recovery", "Timeout", "Authored"), scenario
    assert profile and re.fullmatch(r"[0-9a-fA-F]{32}", profile), profile
    assert result["project"] == "GirlSavior", result["project"]
    user_dir = (output / "User").resolve()
    assert saved.resolve().is_relative_to(user_dir), f"Saved directory escaped {user_dir}: {saved}"
    assert not levels.is_in_play_in_editor(), "A PIE session already exists"
    if replay_id:
        records.mkdir(parents=True, exist_ok=True)
        replay = json.loads((output / "ReplayInput.json").read_text(encoding="utf-8-sig"))
        assert replay["runId"].lower() == replay_id.lower(), replay["runId"]
        target = records / f'{replay["runId"]}.json'
        if not target.is_file():
            shutil.copyfile(output / "ReplayInput.json", target)
    assert unreal.EditorLoadingAndSavingUtils.load_map(camp), camp
    levels.editor_request_begin_play()
    deadline = time.monotonic() + 55
    while True:
        world = editor.get_game_world()
        observe(world)
        if (world and "UEDPIE" in world.get_path_name() and game.get_player_pawn(world, 0)
                and game.get_time_seconds(world) >= 0.5):
            assert world.get_path_name().endswith(".CampPrototype"), world.get_path_name()
            assert "CampPlayerController" in snapshot(world)["controller"], snapshot(world)
            break
        assert time.monotonic() < deadline, "Timed out waiting for Camp PIE world and local pawn"
        yield
    with log_path.open("rb") as trace:
        trace.seek(0, 2)
        command = f"GirlSavior.TestGeneratedExpedition {scenario} {expected_length}"
        result["probe"] = command
        unreal.log(f"GIRLSAVIOR_14C_QA_START {command} in {world.get_path_name()}")
        unreal.SystemLibrary.execute_console_command(world, command, game.get_player_controller(world, 0))
        deadline = time.monotonic() + 43
        buffer = b""
        marker = None
        while time.monotonic() < deadline and marker is None:
            observe(editor.get_game_world())
            buffer += trace.read()
            while b"\n" in buffer and marker is None:
                line, buffer = buffer.split(b"\n", 1)
                marker = marker_pattern.search(line.decode("utf-8", errors="replace"))
            yield
    assert marker, "No final native probe marker in Editor.log"
    result["nativeMarker"] = marker.group(0)
    assert marker[1] == "PASS", marker[0]
    final = editor.get_game_world()
    observe(final)
    result["final"] = snapshot(final)
    expected_map = {"Generated": "RescueLioraGenerated", "Fallback": "RescueLiora", "Authored": "RescueLiora",
                    "Reject": "CampPrototype", "Recovery": "CampPrototype", "Timeout": "CampPrototype"}[scenario]
    assert result["final"]["world"].endswith("." + expected_map), result["final"]
    if scenario in ("Generated", "Fallback"):
        assert result["final"]["inputAvailable"], result["final"]
        run = run_pattern.search(marker[2])
        assert run, marker[0]
        published_record(run[1])
    elif scenario == "Reject":
        assert len({sample["world"] for sample in result["samples"]}) == 1, result["samples"]
    elif scenario in ("Recovery", "Timeout"):
        assert any(sample["world"].endswith(".RescueLioraGenerated") and sample.get("inputAvailable") is False
                   for sample in result["samples"]), result["samples"]
    result["verified"] = True


def tick(_delta):
    try:
        next(probe)
        return
    except StopIteration:
        pass
    except Exception:
        result["exception"] = traceback.format_exc()
        unreal.log_error(result["exception"])
    (output / "Result.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    if levels.is_in_play_in_editor():
        levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
probe = run()
handle = unreal.register_slate_post_tick_callback(tick)
