"""Measure the same stationary PIE spawn after warmup, with no passage driver active."""
import json
from pathlib import Path
import statistics
import time
import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir()))
assert editor.get_editor_world().get_name() == "SeamlessWorld"
started = time.perf_counter()
frames = []
last = None


def measure():
    global last
    while not editor.get_game_world() or not ue.GameplayStatics.get_player_pawn(editor.get_game_world(), 0):
        if time.perf_counter() - started > 45:
            raise RuntimeError("PIE did not start")
        yield
    world = editor.get_game_world()
    pawn = ue.GameplayStatics.get_player_pawn(world, 0)
    for cmd in ("t.MaxFPS 0", "r.VSync 0", "r.VSyncEditor 0", "t.MaxFPS", "r.VSync", "r.VSyncEditor"):
        ue.SystemLibrary.execute_console_command(world, cmd)
    warm = time.perf_counter() + 6
    while time.perf_counter() < warm:
        yield
    camera = ue.GameplayStatics.get_player_camera_manager(world, 0)
    ue.log("CAMP70 CAMERA " + str(camera.get_camera_location()) + " pawn " + str(pawn.get_actor_location()))
    ue.SystemLibrary.execute_console_command(world, "Shot showui")
    for _ in range(120):
        yield
    last = time.perf_counter()
    for _ in range(600):
        yield
        now = time.perf_counter()
        frames.append((now - last) * 1000)
        last = now
    record = dict(pawn=str(pawn.get_actor_location()), camera=str(camera.get_camera_location()),
                  median=statistics.median(frames), p95=sorted(frames)[569], frames=frames)
    (root / "Camp70Frames.json").write_text(json.dumps(record))
    levels.editor_request_end_play()
    while levels.is_in_play_in_editor():
        yield


def tick(delta):
    try:
        next(run)
        return
    except StopIteration:
        pass
    except Exception as error:
        ue.log_error(str(error))
    ue.unregister_slate_post_tick_callback(handle)
    ue.SystemLibrary.quit_editor()


ue.EditorPythonScripting.set_keep_python_script_alive(True)
levels.editor_request_begin_play_with_settings(levels.get_play_settings())
run = measure()
handle = ue.register_slate_post_tick_callback(tick)
