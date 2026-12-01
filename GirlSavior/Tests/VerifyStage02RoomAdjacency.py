"""Controlled PIE regression for room geometry, height filtering and live WallInset edits."""
import json
import math
from contextlib import ExitStack
from pathlib import Path

import unreal


world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
assert world, 'Start PIE before running the probe'
hero = unreal.GameplayStatics.get_player_pawn(world, 0)
camera = unreal.GameplayStatics.get_player_camera_manager(world, 0)
rooms = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.GirlSaviorCameraRoomBounds)
assert hero and camera and len(rooms) == 2, 'Expected a player, camera and two room bounds'
neighbor = max(rooms, key=lambda actor: actor.get_actor_location().x)
settings = camera.get_editor_property('camera_settings')
movement = hero.get_movement_component()
assert settings and movement
output = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / 'Stage2' / 'RoomAdjacency.json'
output.parent.mkdir(parents=True, exist_ok=True)

cases = [('touching', 1800, 0, 300, 1100, 1100), ('different_floor', 1800, 1000, 300, 1100, 900),
         ('gap_below_inset', 2099, 0, 300, 1100, 1100), ('gap_equal_inset', 2100, 0, 300, 1100, 900),
         ('live_inset', 1800, 0, 150, -1100, -1050)]
state = {'index': 0, 'frames': 0, 'started': 0}
result = {'samples': [], 'failures': []}
offset = math.cos(math.radians(35)) * math.sqrt(.5) * 1600
cleanup = ExitStack()
cleanup.callback(camera.request_follow_snap)
cleanup.callback(movement.set_editor_property, 'velocity', movement.get_editor_property('velocity').copy())
cleanup.callback(movement.set_movement_mode, movement.movement_mode, movement.custom_movement_mode)
cleanup.callback(hero.set_actor_transform, hero.get_actor_transform(), False, True)
cleanup.callback(settings.set_editor_property, 'wall_inset', settings.get_editor_property('wall_inset'))
cleanup.callback(neighbor.set_actor_transform, neighbor.get_actor_transform(), False, True)


def begin_sample():
    _, x, z, inset, body, _ = cases[state['index']]
    neighbor.set_actor_location(unreal.Vector(x, 0, z), False, True)
    settings.set_editor_property('wall_inset', inset)
    hero.set_actor_location(unreal.Vector(body, 0, 90), False, True)
    camera.request_follow_snap()
    state['started'] = unreal.GameplayStatics.get_time_seconds(world)


def tick(delta_seconds):
    try:
        state['frames'] += 1
        elapsed = unreal.GameplayStatics.get_time_seconds(world) - state['started']
        if elapsed < .1 and state['frames'] < 2000:
            return
        name, _, _, _, _, expected = cases[state['index']]
        actual = camera.get_camera_location().x + offset
        result['samples'].append({'case': name, 'expected_anchor_x': expected, 'actual_anchor_x': actual})
        if not math.isfinite(actual) or abs(actual - expected) > .1:
            result['failures'].append(name)
        state['index'] += 1
        if state['index'] < len(cases):
            if state['frames'] < 2000:
                begin_sample()
                return
            result['failures'].append('frame_budget')
    except Exception as error:
        result['failures'].append(str(error))
    try:
        cleanup.close()
    except Exception as error:
        result['failures'].append('restore: ' + str(error))
    result['passed'] = not result['failures']
    output.write_text(json.dumps(result, indent=2), encoding='utf-8')
    unreal.log('Room adjacency live checks passed=' + str(result['passed']))


try:
    movement.stop_movement_immediately()
    movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
    begin_sample()
    cleanup.callback(unreal.unregister_slate_post_tick_callback, unreal.register_slate_post_tick_callback(tick))
except BaseException:
    cleanup.close()
    raise
