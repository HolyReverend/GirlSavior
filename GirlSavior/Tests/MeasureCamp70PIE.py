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
    if ue.SystemLibrary.parse_param(ue.SystemLibrary.get_command_line(), "CampObjectDetails"):
        yield from details(world, pawn)
    levels.editor_request_end_play()
    while levels.is_in_play_in_editor():
        yield


def details(world, pawn):
    # Preview both poses on the same components. The packaged walk verifies saved levels.
    game = ue.GameplayStatics
    controller = game.get_player_controller(world, 0)
    ue.SystemLibrary.execute_console_command(world, "Summon /Script/Engine.CameraActor")
    for _ in range(10):
        yield
    camera = game.get_all_actors_of_class(world, ue.CameraActor)[-1]
    lens = camera.get_component_by_class(ue.CameraComponent)
    parts = []
    manifest = {}
    def vector(v):
        return [round(c, 4) for c in (v.x, v.y, v.z)]
    def describe(component):
        rotation = component.get_world_rotation()
        return dict(position=vector(component.get_world_location()),
                    rotation=[round(a, 4) for a in (rotation.pitch, rotation.yaw, rotation.roll)],
                    scale=vector(component.get_world_scale()),
                    collision=str(component.get_collision_enabled()),
                    tags=[str(t) for t in component.get_editor_property("component_tags")])

    for actor in game.get_all_actors_with_tag(world, "CampObjectsV1"):
        group = manifest[actor.get_name()] = {}
        for box in actor.get_components_by_class(ue.BoxComponent):
            group[box.get_name()] = dict(describe(box), extent=vector(box.get_unscaled_box_extent()))
        for mesh in actor.get_components_by_class(ue.ProceduralMeshComponent):
            assert mesh.get_num_sections() == 1 and mesh.get_num_materials() == 1
            assert not mesh.is_query_collision_enabled()
            material = mesh.get_material(0)
            if isinstance(material, ue.MaterialInstanceDynamic):
                material = material.get_editor_property("parent")
            assert isinstance(material, ue.MaterialInstanceConstant), material
            group[mesh.get_name()] = dict(describe(mesh), material=material.get_path_name())
            parts.append(mesh)
            ue.log("CAMP74 PART " + mesh.get_path_name() + " " + str(mesh.get_editor_property("component_tags"))
                   + " " + str(mesh.get_material(0)))
    assert len(parts) == 12, len(parts)
    assert len(manifest) == 5, manifest
    (root / "CampObjects.json").write_text(json.dumps(manifest, sort_keys=True, indent=2))
    for name, xyz, distance in (
            ("Table", (-325, -345, 53), 285), ("Survey", (-325, -345, 53), 285),
            ("Hearth", (20, 60, 53), 315), ("Workshop", (-550, 555, 57), 315),
            ("Plot", (560, -350, 45), 430), ("Shelter", (560, -350, 88), 430)):
        if name in ("Survey", "Shelter"):
            for part in parts:
                tags = [str(tag) for tag in part.get_editor_property("component_tags")]
                if "CampSurvey" in tags or (name == "Shelter" and "CampBuilt" in tags):
                    part.set_visibility(True)
                    part.set_hidden_in_game(False)
                if name == "Shelter" and "CampPlot" in tags:
                    part.set_visibility(False)
        focus = ue.Vector(*xyz)
        eye = focus + ue.Vector(-distance, -distance, distance*.92)
        camera.set_actor_location_and_rotation(eye, ue.MathLibrary.find_look_at_rotation(eye, focus), False, True)
        lens.set_field_of_view(44)
        controller.set_view_target_with_blend(camera, 0.0)
        for side in (-1, 1):
            pawn.set_actor_location(ue.Vector(xyz[0]+side*295, xyz[1]-side*245, 90.15), False, True)
            for _ in range(55):
                yield
            ue.log(f"CAMP74 VIEW {name} {side}")
            ue.SystemLibrary.execute_console_command(world, "Shot")
            for _ in range(10):
                yield
    controller.set_view_target_with_blend(pawn, 0.0)
    camera.destroy_actor()
    game.get_all_actors_of_class(world, ue.GirlSaviorLivingShelterSite)[0].set_actor_tick_enabled(True)
    for x, y in ((677, -282), (791, -165), (342, -521)):
        pawn.set_actor_location(ue.Vector(x, y, 90.15), False, True)
        for _ in range(90):
            yield
        ue.log(f"CAMP74 SIGHTLINE {pawn.get_actor_location()}")
        ue.SystemLibrary.execute_console_command(world, "Shot")
        for _ in range(10):
            yield
    ue.log("CAMP74 DETAILS PASS")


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
