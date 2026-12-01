"""Run the 9D matrix in fresh rendered PIE worlds and archive the native measurements."""

import json
import re
import time
import traceback
from itertools import product
from pathlib import Path

import unreal


WEAPONS = ("Pistol", "Shotgun", "AssaultRifle")
LOADOUTS = (("None", "None"), ("Liora", "None"), ("Ida", "None"), ("Saira", "None"),
            ("Liora", "Ida"), ("Liora", "Saira"), ("Ida", "Saira"))
SCENARIOS = {
    "Finite": ("CampPrototype", "GirlSavior.TestHeroineSupport Finite", "9D FINITE RESULT "),
    "Rescue": ("RescueLiora", "GirlSavior.TestMixedSupportRescue", "9D RESCUE ROW "),
}
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
GAME = unreal.GameplayStatics


def argument(name, default=None):
    match = re.search(rf'(?:^|\s)-{name}=(?:"([^"]*)"|(\S+))', unreal.SystemLibrary.get_command_line())
    return (match[1] or match[2]) if match else default


SCENARIO = argument("MixedSupport9DSource", "Finite")
MAP, COMMAND, PREFIX = SCENARIOS[SCENARIO]
OUTPUT = Path(argument("MixedSupport9DOutput"))
LOG = OUTPUT / "Run.log"
OUTPUT.mkdir(parents=True, exist_ok=True)
RESOLUTION = tuple(map(int, argument("MixedSupport9DSize", "1280x720").split("x")))
CELL_FILTER = set(argument("MixedSupport9DCell", "").split(",")) - {""}
RECORD = argument("MixedSupport9DRecord", "0") == "1"
CASES = [(weapon, *slots) for weapon, slots in product(WEAPONS, LOADOUTS)
         if not CELL_FILTER or CELL_FILTER.intersection((weapon, "-".join((weapon, *slots))))]
assert CASES, CELL_FILTER
RESULT = {"scenario": SCENARIO, "resolution": RESOLUTION, "rows": [], "issues": [], "complete": False}


def execute(world, command):
    unreal.SystemLibrary.execute_console_command(world, command)


def wait_until(predicate, label, timeout=16):
    deadline = time.monotonic() + timeout
    while not predicate():
        if time.monotonic() >= deadline:
            raise RuntimeError(f"Timed out waiting for {label}")
        yield


def current_world():
    world = EDITOR.get_game_world()
    return world if world and "UEDPIE" in world.get_path_name() else None


def desaturate(world):
    volumes = GAME.get_all_actors_of_class(world, unreal.PostProcessVolume)
    if not volumes:
        execute(world, "Summon /Script/Engine.PostProcessVolume")
        volumes = GAME.get_all_actors_of_class(world, unreal.PostProcessVolume)
    assert volumes, "No post-process volume in the disposable PIE world"
    volume = volumes[0]
    settings = volume.get_editor_property("settings")
    settings.set_editor_property("override_color_saturation", True)
    settings.set_editor_property("color_saturation", unreal.Vector4(0.1, 0.1, 0.1, 1.0))
    volume.set_editor_property("settings", settings)
    volume.set_editor_property("unbound", True)
    volume.set_editor_property("priority", 10000.0)
    volume.set_editor_property("blend_weight", 1.0)


def capture(world, folder, name):
    execute(world, f'Shot showui -nosuffix filename="{folder / name}"')


def write_status():
    (OUTPUT / "Replay.json").write_text(json.dumps(RESULT, ensure_ascii=False, indent=2), encoding="utf-8")


def measurement_error(row, case):
    slots = row.get("slots", [row.get("slot1"), row.get("slot2")])
    if row.get("weapon") != case[0] or list(slots) != list(case[1:]) or not row.get("runId"):
        return "Native result did not match the requested run"
    if SCENARIO == "Finite":
        if not row.get("valid") or row["outcome"] not in ("cleared", "defeated", "timeout"):
            return f"Finite fight setup failed: {row.get('reason') or row.get('outcome')}"
        if not row["shotGroups"]:
            return "No actual player shots in the finite fight"
    else:
        if row["outcome"] not in ("charged", "defeated", "timeout") or row["activationAt"] <= 0:
            return f"No measured rescue hold: {row.get('outcome')}"
        if not row["shots"]:
            return "No actual player shots in the rescue arena"
    return None


def replay_case(case):
    weapon, slot1, slot2 = case
    label = "-".join(case)
    trial_folder = OUTPUT / label
    if RECORD:
        trial_folder.mkdir(exist_ok=True)
    assert unreal.EditorLoadingAndSavingUtils.load_map(f"/Game/Maps/TestMaps/{MAP}")
    play_settings = LEVELS.get_play_settings()
    play_settings.set_editor_property("play_number_of_clients", 1)
    LEVELS.editor_request_begin_play_with_settings(play_settings)
    yield from wait_until(lambda: current_world() and GAME.get_player_character(current_world(), 0), "primary PIE pawn")
    world = current_world()
    assert world.get_path_name().endswith(MAP), world.get_path_name()
    yield from wait_until(lambda: GAME.get_time_seconds(world) >= 0.8, "route initialization")
    with LOG.open("rb") as trace:
        trace.seek(0, 2)
        execute(world, f"{COMMAND} {weapon} {slot1} {slot2}")
        deadline = time.monotonic() + (95 if SCENARIO == "Rescue" else 72)
        text_buffer = ""
        frame_times = []
        last_frame = -1.0
        rendered_world = None
        next_read = 0.0
        while time.monotonic() < deadline:
            world = current_world()
            if world and not world.get_path_name().endswith("CampPrototype") and GAME.get_player_character(world, 0):
                if world != rendered_world:
                    width, height = RESOLUTION
                    execute(world, f"GirlSavior.TestFeedback Viewport {width} {height}")
                    execute(world, "GirlSavior.TestFeedback MeasureView")
                    if RECORD:
                        desaturate(world)
                    rendered_world = world
                now = GAME.get_time_seconds(world)
                if RECORD and now - last_frame >= 1.0 / 15.0:
                    capture(world, trial_folder, f"Frame{len(frame_times):04}.png")
                    frame_times.append({"game": now, "utc": time.time()})
                    last_frame = now
            if time.monotonic() >= next_read:
                next_read = time.monotonic() + 0.2
                text_buffer += trace.read().decode("utf-8", errors="replace")
                complete, _, text_buffer = text_buffer.rpartition("\n") if "\n" in text_buffer else ("", "", text_buffer)
                for line in complete.splitlines():
                    if "9D RESCUE ERROR " in line:
                        raise RuntimeError(line)
                    if PREFIX in line:
                        row = json.loads(line.split(PREFIX, 1)[1])
                        row["requested"] = {"weapon": weapon, "slots": [slot1, slot2]}
                        RESULT["rows"].append(row)
                        if RECORD:
                            (trial_folder / "FrameTimes.json").write_text(json.dumps(frame_times), encoding="utf-8")
                        write_status()
                        if error := measurement_error(row, case):
                            raise RuntimeError(error)
                        yield
                        return
            yield
    raise RuntimeError(f"No final measurement for {label}")


def run():
    for case in CASES:
        try:
            yield from replay_case(case)
        except Exception:
            RESULT["issues"].append({"case": case, "error": traceback.format_exc()})
            unreal.log_error(RESULT["issues"][-1]["error"])
        finally:
            write_status()
        if LEVELS.is_in_play_in_editor():
            LEVELS.editor_request_end_play()
            yield from wait_until(lambda: not LEVELS.is_in_play_in_editor(), "PIE teardown")
            yield
        if RESULT["issues"] and len(RESULT["rows"]) <= len(RESULT["issues"]):
            break
    RESULT["complete"] = len(RESULT["rows"]) == len(CASES) and not RESULT["issues"]


def tick(_delta):
    try:
        next(replay)
        return
    except StopIteration:
        pass
    except Exception:
        RESULT["issues"].append({"error": traceback.format_exc()})
        unreal.log_error(RESULT["issues"][-1]["error"])
    write_status()
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
replay = run()
handle = unreal.register_slate_post_tick_callback(tick)
