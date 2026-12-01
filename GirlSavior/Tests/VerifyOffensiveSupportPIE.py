"""Replay the 9A combat lanes in fresh rendered PIE worlds. Native 9A events go to the editor log."""

import json
import time
import traceback
from pathlib import Path

import unreal


LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
OUTPUT = Path(__file__).resolve().parents[1] / "Saved" / "MixedCombatSupport" / "9A" / "PIE"
SCENARIOS = ("Trace", "Control", "Ida", "Turret", "HitchDefault", "HitchLatest")


def command(world, text):
    unreal.SystemLibrary.execute_console_command(world, text)


def feedback(world, text):
    command(world, f"GirlSavior.TestFeedback {text}")


def probe(world, text):
    command(world, f"GirlSavior.TestOffensiveSupport {text}")


def game_time(world):
    return unreal.GameplayStatics.get_time_seconds(world)


def wait_until(predicate, description, timeout=7):
    end = time.monotonic() + timeout
    while not predicate():
        if time.monotonic() >= end:
            raise RuntimeError(f"Timed out waiting for {description}")
        yield


def wait_game(world, end):
    yield from wait_until(lambda: game_time(world) >= end, f"game time {end:.3f}")


def select_slot(world, fire, slot):
    feedback(world, f"Slot {slot} Down")
    yield from wait_until(lambda: fire.get_active_weapon_slot() == slot - 1, f"weapon slot {slot}")
    feedback(world, f"Slot {slot} Up")
    yield


def fire_for(world, duration):
    end = game_time(world) + duration
    feedback(world, "Fire Down")
    yield from wait_game(world, end)
    feedback(world, "Fire Up")
    yield


def pause(world, label):
    game_before = game_time(world)
    assert unreal.GameplayStatics.set_game_paused(world, True), f"{label} pause failed"
    wall_end = time.monotonic() + 0.25
    yield from wait_until(lambda: time.monotonic() >= wall_end, f"{label} pause sample")
    assert game_time(world) == game_before, f"{label} game time advanced during pause"
    probe(world, f"Snapshot {label}")
    assert unreal.GameplayStatics.set_game_paused(world, False), f"{label} unpause failed"
    yield


def screenshot(world, label):
    path = (OUTPUT / f"{label}.png").resolve()
    command(world, f'Shot showui -nosuffix filename="{path}"')


def trace_lane(world, hero, fire):
    loc = hero.get_actor_location()
    feedback(world, f"Aim {loc.x + 220} {loc.y}")
    yield from select_slot(world, fire, 2)
    probe(world, "Snapshot TraceBefore")
    volley = game_time(world)
    yield from fire_for(world, 0.065)
    yield from wait_game(world, volley + 0.33)
    probe(world, "Snapshot TraceVolley")
    screenshot(world, "TraceVolley")
    yield
    yield from select_slot(world, fire, 3)
    yield from wait_game(world, volley + 1.0)
    yield from fire_for(world, 0.05)
    yield from wait_game(world, volley + 1.18)
    probe(world, "Snapshot TraceRifle")
    yield from pause(world, "TracePaused")
    yield from wait_game(world, volley + 1.75)
    probe(world, "Snapshot TraceOnlyA")
    yield from wait_game(world, volley + 2.8)
    probe(world, "Snapshot TraceClear")


def weapon_lane(world, hero, fire, mode):
    loc = hero.get_actor_location()
    feedback(world, f"Aim {loc.x + 220} {loc.y}")
    for slot, duration in ((1, 0.92), (2, 1.59), (3, 0.48)):
        yield from select_slot(world, fire, slot)
        probe(world, f"Snapshot {mode}Cadence{slot}")
        yield from fire_for(world, duration)
        yield from wait_game(world, game_time(world) + 0.76)
    if mode != "Ida":
        return
    yield from select_slot(world, fire, 2)
    shotgun = game_time(world)
    feedback(world, "Fire Down")
    yield from wait_game(world, shotgun + 0.13)
    probe(world, "Snapshot IdaBeforeSwitch")
    yield from select_slot(world, fire, 1)
    probe(world, "Snapshot IdaAfterSwitch")
    yield from wait_game(world, shotgun + 0.24)
    feedback(world, "Fire Up")
    yield from fire_for(world, 0.045)
    probe(world, "Snapshot IdaReleasedEarly")
    yield from pause(world, "IdaPaused")
    yield from wait_game(world, shotgun + 0.49)
    feedback(world, "Fire Down")
    feedback(world, "Move Down")
    yield from wait_game(world, shotgun + 0.52)
    feedback(world, "DashKey Down")
    yield from wait_game(world, shotgun + 0.77)
    feedback(world, "DashKey Up")
    feedback(world, "Move Up")
    feedback(world, "Fire Up")
    probe(world, "Snapshot IdaAfterPistol")


def turret_lane(world, hero, mode):
    yield from wait_game(world, game_time(world) + 0.2)
    probe(world, f"Snapshot {mode}Placed")
    start = game_time(world)
    if mode.startswith("Hitch"):
        probe(world, "Suspend")
        # Skip encounter support updates while the real game and camera keep ticking.
        yield from wait_game(world, start + 1.76)
        probe(world, f"Snapshot {mode}BeforeResume")
        probe(world, "Resume")
        yield
        probe(world, f"Snapshot {mode}AfterResume")
        yield from pause(world, f"{mode}Paused")
    else:
        hero.add_actor_world_offset(unreal.Vector(0, -135, 0), False, True)
        yield from wait_game(world, start + 0.1)
        screenshot(world, "TurretDeployed")
        yield from wait_game(world, start + 1.10)
        probe(world, "TargetAway")
        yield from pause(world, "TurretPaused")
        yield from wait_game(world, start + 2.12)
        probe(world, "TargetBack")
    yield from wait_game(world, start + 4.12)
    probe(world, f"Snapshot {mode}Ended")
    if mode == "Turret":
        screenshot(world, "TurretEnded")
        yield


def run_scenario(mode):
    assert not LEVELS.is_in_play_in_editor()
    LEVELS.editor_request_begin_play_with_settings(LEVELS.get_play_settings())
    yield from wait_until(lambda: EDITOR.get_game_world() is not None, f"{mode} PIE world", 20)
    world = EDITOR.get_game_world()
    assert "UEDPIE" in world.get_path_name()
    hero = unreal.GameplayStatics.get_player_character(world, 0)
    encounters = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.GirlSaviorCombatEncounter)
    assert hero and len(encounters) == 1
    encounter = encounters[0]
    yield from wait_until(lambda: encounter.get_hero() == hero, f"{mode} hero binding")
    room = encounter.get_editor_property("rooms")[0]
    loc = room.get_editor_property("volume").get_world_location()
    hero.set_actor_location(unreal.Vector(loc.x, loc.y, hero.get_actor_location().z), False, True)
    yield from wait_until(lambda: encounter.get_run_state() == unreal.GirlSaviorRunState.ACTIVE, f"{mode} encounter activation")
    feedback(world, "Viewport 1280 720")
    feedback(world, "Focus Background")
    yield
    mode_arg = {"HitchDefault": "Turret", "HitchLatest": "Latest"}.get(mode, mode)
    probe(world, f"Observe {mode_arg}")
    yield from wait_game(world, game_time(world) + 0.24)
    fire = hero.get_fire_component()
    if mode == "Trace":
        yield from trace_lane(world, hero, fire)
    elif mode in ("Control", "Ida"):
        yield from weapon_lane(world, hero, fire, mode)
    else:
        yield from turret_lane(world, hero, mode)
    probe(world, "Close")
    yield
    LEVELS.editor_request_end_play()
    yield from wait_until(lambda: not LEVELS.is_in_play_in_editor(), f"{mode} PIE shutdown")
    yield


def run_all():
    for mode in SCENARIOS:
        unreal.log(f"9A scenario begin {mode}")
        yield from run_scenario(mode)
        results["recorded"].append(mode)
        unreal.log(f"9A scenario end {mode}")


def tick(_delta):
    try:
        next(replay)
        return
    except StopIteration:
        pass
    except Exception:
        results["error"] = traceback.format_exc()
        unreal.log_error(results["error"])
    (OUTPUT / "Replay.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.SystemLibrary.quit_editor()


OUTPUT.mkdir(parents=True, exist_ok=True)
results = {"recorded": []}
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
try:
    assert unreal.EditorLoadingAndSavingUtils.load_map("/Game/Maps/TestMaps/CombatPrototypeRoute")
    LEVELS.get_play_settings().set_editor_property("play_number_of_clients", 1)
    replay = run_all()
    handle = unreal.register_slate_post_tick_callback(tick)
except Exception:
    results["error"] = traceback.format_exc()
    (OUTPUT / "Replay.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log_error(results["error"])
    unreal.SystemLibrary.quit_editor()
