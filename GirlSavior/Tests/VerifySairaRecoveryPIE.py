"""Verify Saira's real HUD and receiver in a dedicated rendered Editor process."""

import json
import re
import time
import traceback
from pathlib import Path

import unreal


LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
GAME = unreal.GameplayStatics
RESOLUTION = re.search(r"-ResX=(\d+)", unreal.SystemLibrary.get_command_line())
WIDTH = int(RESOLUTION[1]) if RESOLUTION else 1280
HEIGHT = 1080 if WIDTH == 1920 else 720
OUTPUT = Path(__file__).resolve().parents[1] / "Saved" / "MixedCombatSupport" / "9B" / f"PIE{WIDTH}"


def command(world, command_text):
    unreal.SystemLibrary.execute_console_command(world, command_text)


def probe(world, step):
    command(world, f"GirlSavior.TestSairaRecovery {step}")


def game_time(world):
    return GAME.get_time_seconds(world)


def wait_until(predicate, description, timeout=9):
    end = time.monotonic() + timeout
    while not predicate():
        if time.monotonic() >= end:
            raise RuntimeError(f"Timed out waiting for {description}")
        yield


def wait_game(world, end):
    timeout = max(9, end - game_time(world) + 5)
    yield from wait_until(lambda: game_time(world) >= end, f"game time {end:.3f}", timeout)


def vitals(world):
    controller = GAME.get_player_controller(world, 0)
    hud = controller.get_hud()
    widget = hud.get_vitals_widget()
    assert widget.is_in_viewport() and widget.get_class().get_name() == "WBP_CombatHUD_C"
    return widget


def check(world, label, barrier, remaining=None, hp=100, seal=None):
    widget = vitals(world)
    text = str(widget.get_displayed_barrier_recharge_text())
    readiness = str(widget.get_displayed_support_readiness(0))
    assert abs(widget.get_displayed_barrier() - barrier) < 0.0001, (label, barrier, widget.get_displayed_barrier())
    assert abs(widget.get_displayed_health() - hp) < 0.0001, (label, hp, widget.get_displayed_health())
    assert widget.is_barrier_recharge_visible() == (remaining is not None), (label, text)
    if remaining is None:
        assert not text, (label, text)
    else:
        assert text == f"Восстановление через {remaining} с", (label, text)
    if seal:
        assert seal in readiness, (label, readiness)
    probe(world, f"Sample {label}")
    results["snapshots"][label] = {"time": game_time(world), "barrier": barrier, "hp": hp,
                                   "recovery_text": text, "seal": readiness}


def screenshot(world, label):
    path = (OUTPUT / f"{label}.png").resolve()
    command(world, f'Shot showui -nosuffix filename="{path}"')
    yield


def hit(world, amount):
    at = game_time(world)
    probe(world, f"Hit {amount}")
    return at


def await_amount(world, barrier):
    yield from wait_until(lambda: abs(vitals(world).get_displayed_barrier() - barrier) < 0.0001,
                          f"visible barrier {barrier}")


def rebind(world, encounter, sample_prefix, overdue=False):
    original = encounter.get_hero()
    probe(world, "Detach")
    yield from wait_until(lambda: not encounter.get_hero(), "production encounter unbind")
    check(world, f"{sample_prefix}Detached", 0, hp=0)
    if overdue:
        yield from wait_game(world, game_time(world) + 6.15)
    probe(world, "Reattach")
    yield from wait_until(lambda: encounter.get_hero() == original, "production encounter rebind")
    assert GAME.get_player_character(world, 0) == original


def regular_lane(world, encounter):
    check(world, "Initial", 13, seal="Ждёт ранения")
    hit(world, 3)
    check(world, "Partial", 10, 6)
    yield from rebind(world, encounter, "Pulse")
    check(world, "PulseReattached", 10, 6)
    yield from screenshot(world, "Partial")
    probe(world, "NextRoom")
    yield
    check(world, "AfterRoomChange", 10, 6)
    first_empty = hit(world, 7)
    check(world, "EmptyWithBase", 3, 6)
    yield from wait_game(world, first_empty + 0.4)
    yield from screenshot(world, "EmptyWithBase")
    yield from await_amount(world, 11)
    assert game_time(world) >= first_empty + 5.99
    check(world, "FirstRefill", 11)
    yield from screenshot(world, "Refilled")

    next_empty = hit(world, 8)
    yield from wait_game(world, next_empty + 4.12)
    check(world, "BeforeRestart", 3, 2)
    restarted = hit(world, 1)
    check(world, "RestartedByBaseOnly", 2, 6)
    yield from wait_game(world, restarted + 0.4)
    yield from screenshot(world, "Restarted")
    yield from rebind(world, encounter, "Early")
    check(world, "EarlyReattached", 2, 6)

    paused_at = game_time(world)
    assert GAME.set_game_paused(world, True)
    wall_end = time.monotonic() + 6.2
    yield from wait_until(lambda: time.monotonic() >= wall_end, "normal pause wall time", 8)
    assert GAME.is_game_paused(world) and game_time(world) == paused_at
    check(world, "PausedAfterSixWallSeconds", 2, 6)
    assert GAME.set_game_paused(world, False)
    yield

    probe(world, "PauseExtraction")
    assert GAME.is_game_paused(world) and encounter.get_run_state() == unreal.GirlSaviorRunState.EXTRACTION_SAVE_PENDING
    check(world, "ExtractionPending", 2)
    wall_end = time.monotonic() + 0.35
    yield from wait_until(lambda: time.monotonic() >= wall_end, "extraction pause wall time")
    probe(world, "ResumeExtraction")
    assert not GAME.is_game_paused(world) and encounter.get_run_state() == unreal.GirlSaviorRunState.ACTIVE
    check(world, "ExtractionResumed", 2, 6)
    yield from await_amount(world, 10)
    assert game_time(world) >= restarted + 5.99
    check(world, "RefilledAfterRestart", 10)

    activated = hit(world, 50)
    check(world, "SealActive", 0, 6, 60, "Действует")
    assert vitals(world).is_barrier_visible()
    yield from wait_game(world, activated + 0.4)
    yield from screenshot(world, "SealActive")
    yield from wait_game(world, activated + 14.15)
    check(world, "SealReadyAtLowHp", 8, hp=60, seal="Ждёт ранения")
    yield from screenshot(world, "SealReady")
    hit(world, 1)
    check(world, "BeforeDefeat", 7, 6, hp=60)
    hit(world, 500)
    assert encounter.get_run_state() == unreal.GirlSaviorRunState.DEFEATED
    yield from await_amount(world, 0)
    yield
    check(world, "AfterDefeat", 0, hp=0)
    yield from screenshot(world, "AfterDefeat")


def overdue_lane(world, encounter):
    check(world, "NewRun", 13, seal="Ждёт ранения")
    hit(world, 3)
    check(world, "BeforeOverdueUnbind", 10, 6)
    yield from rebind(world, encounter, "Overdue", overdue=True)
    check(world, "OverdueReattached", 13)
    hit(world, 10)
    check(world, "BeforeExit", 3, 6)
    probe(world, "Exit")
    yield from wait_until(lambda: encounter.get_run_state() == unreal.GirlSaviorRunState.SUCCEEDED, "authored exit")
    # The base barrier remains at three. The native sample separately verifies the support cap is gone.
    yield
    check(world, "AfterExit", 3)
    yield from screenshot(world, "AfterExit")


def run_lane(name, observe):
    assert not LEVELS.is_in_play_in_editor()
    settings = LEVELS.get_play_settings()
    settings.set_editor_property("play_number_of_clients", 1)
    LEVELS.editor_request_begin_play_with_settings(settings)
    yield from wait_until(lambda: EDITOR.get_game_world() is not None, f"{name} PIE world", 20)
    world = EDITOR.get_game_world()
    assert "UEDPIE" in world.get_path_name()
    original = GAME.get_player_character(world, 0)
    encounters = GAME.get_all_actors_of_class(world, unreal.GirlSaviorCombatEncounter)
    assert original and len(encounters) == 1
    encounter = encounters[0]
    yield from wait_until(lambda: encounter.get_hero() == original, "initial hero binding")
    center = encounter.get_editor_property("rooms")[0].get_editor_property("volume").get_world_location()
    original.set_actor_location(unreal.Vector(center.x, center.y, original.get_actor_location().z), False, True)
    yield from wait_until(lambda: encounter.get_run_state() == unreal.GirlSaviorRunState.ACTIVE, "first combat room")
    command(world, f"GirlSavior.TestFeedback Viewport {WIDTH} {HEIGHT}")
    command(world, "GirlSavior.TestFeedback MeasureView")
    probe(world, "Setup 5")
    yield from wait_until(lambda: encounter.get_hero() and encounter.get_hero() != original, "fixture hero rebind")
    assert GAME.get_player_character(world, 0) == encounter.get_hero()
    original.set_actor_hidden_in_game(True)
    command(world, "GirlSavior.TestFeedback Focus Background")
    yield from wait_game(world, game_time(world) + 1.0)
    yield from observe(world, encounter)
    results["lanes"].append(name)
    LEVELS.editor_request_end_play()
    yield from wait_until(lambda: not LEVELS.is_in_play_in_editor(), "PIE teardown")
    yield


def run_all():
    yield from run_lane("regular", regular_lane)
    yield from run_lane("overdue", overdue_lane)
    results["passed"] = True


def finish():
    (OUTPUT / "Results.json").write_text(json.dumps(results, ensure_ascii=False, indent=2), encoding="utf-8")
    unreal.SystemLibrary.quit_editor()


def tick(_delta):
    try:
        next(replay)
        return
    except StopIteration:
        pass
    except Exception:
        results["error"] = traceback.format_exc()
        unreal.log_error(results["error"])
    unreal.unregister_slate_post_tick_callback(handle)
    finish()


OUTPUT.mkdir(parents=True, exist_ok=True)
results = {"resolution": [WIDTH, HEIGHT], "passed": False, "lanes": [], "snapshots": {}}
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
try:
    assert unreal.EditorLoadingAndSavingUtils.load_map("/Game/Maps/TestMaps/CombatPrototypeRoute")
    replay = run_all()
    handle = unreal.register_slate_post_tick_callback(tick)
except Exception:
    results["error"] = traceback.format_exc()
    unreal.log_error(results["error"])
    finish()
