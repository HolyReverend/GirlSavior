"""Build missing Step 56 packages. Re-run in a fresh commandlet for a disk-only inspection."""
import unreal as ue

LEVEL = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
ASSETS = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
EDITOR = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
ROOT = "/Game/Blueprints/Expeditions/Passages"
WORLD = "/Game/Maps/SeamlessWorld"
CAMP = "/Game/Maps/SeamlessCamp"
MOCK = "/Game/Maps/TestMaps/SeamlessMock"
V = ue.Vector
Y = 245
CUBE = ue.load_asset("/Engine/BasicShapes/Cube")


def blueprint(name, parent, index=None):
    path = ROOT + "/" + name
    if not ASSETS.does_asset_exist(path):
        factory = ue.BlueprintFactory()
        factory.set_editor_property("parent_class", parent.static_class())
        bp = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, ROOT, ue.Blueprint, factory)
        ue.BlueprintEditorLibrary.compile_blueprint(bp)
        if index is not None:
            ue.get_default_object(bp.generated_class()).set_editor_property("section_index", index)
        assert ASSETS.save_loaded_asset(bp, False)
    return ASSETS.load_blueprint_class(path)


def settings():
    return EDITOR.get_editor_world().get_world_settings()


def actors():
    return {a.get_actor_label(): a for a in ACTORS.get_all_level_actors()}


def place(cls, label, x, y=Y, z=0):
    a = ACTORS.spawn_actor_from_class(cls, V(x, y, z))
    assert a
    if isinstance(a, ue.GirlSaviorPassageArt):
        a.set_editor_property("section_index", int(label.split(".")[1]))
    a.set_actor_label(label)
    a.set_editor_property("tags", [label])
    return a


def box(label, x, y, z, length, width, height, hidden=True):
    a = place(ue.StaticMeshActor, label, x, y, z)
    mesh = a.static_mesh_component
    mesh.set_mobility(ue.ComponentMobility.MOVABLE)
    mesh.set_static_mesh(CUBE)
    mesh.set_collision_profile_name("BlockAll")
    a.set_actor_scale3d(V(length / 100, width / 100, height / 100))
    a.set_actor_hidden_in_game(hidden)
    if not hidden:
        mesh.set_material(0, ue.load_asset("/Game/Art/Materials/Camp/M_CampStone"))
    return a


def room(label, x, length, width, clear):
    box(label + ".Floor", x + length / 2, Y, -20, length, width, 40)
    for sign in (-1, 1):
        box(label + ".Side" + str(sign), x + length / 2, Y + sign * (clear / 2 + 20), 150, length, 40, 300)


def door(label, x, span):
    for sign in (-1, 1):
        box(label + ".Jamb" + str(sign), x, Y + sign * (span + 340) / 4, 150, 40, (span - 340) / 2, 300)
    a = place(ue.GirlSaviorCombatDoor, label, x, Y, 150)
    a.set_editor_property("starts_open", False)
    a.visual.set_hidden_in_game(True)


def camp():
    assert LEVEL.new_level_from_template(CAMP, "/Game/Maps/TestMaps/CampPrototype")
    settings().set_editor_property("default_game_mode", None)
    for a in ACTORS.get_all_level_actors():
        if isinstance(a, (ue.PlayerStart, ue.DirectionalLight, ue.SkyLight, ue.SkyAtmosphere)) or a.get_actor_label() == "Perimeter_X1100":
            assert ACTORS.destroy_actor(a)
    for i, (start, end) in enumerate(((-800, Y - 400), (Y + 400, 800))):
        box(f"Perimeter.Wing{i}", 1100, (start + end) / 2, 30, 34, end - start, 60, False)
    place(ENTRANCE, "Gathering", 1100)
    assert LEVEL.save_current_level()


def light_camp():
    # Keep one persistent sun. Its contribution fades with distance into gallery A.
    key = place(ue.DirectionalLight, "Camp_KeyLight", 0, 0, 800)
    key.set_actor_rotation(ue.Rotator(pitch=-58, yaw=135), False)
    sun = key.get_component_by_class(ue.DirectionalLightComponent)
    sun.set_mobility(ue.ComponentMobility.MOVABLE)
    sun.set_editor_property("intensity", 3.2)
    sun.set_editor_property("light_color", ue.Color(r=255, g=242, b=227, a=255))
    place(ue.SkyAtmosphere, "Camp_SkyAtmosphere", 0, 0)
    sky = place(ue.SkyLight, "Camp_Ambient", 0, 0)
    fill = sky.get_component_by_class(ue.SkyLightComponent)
    fill.set_mobility(ue.ComponentMobility.MOVABLE)
    fill.set_editor_property("intensity", 0.6)


def persistent():
    assert LEVEL.new_level_from_template(WORLD, "/Game/Maps/TestMaps/ExpeditionRoomConnections")
    settings().set_editor_property("default_game_mode", ue.GirlSaviorSeamlessGameMode.static_class())
    for a in sorted(ACTORS.get_all_level_actors(), key=lambda actor: actor.get_attach_parent_actor() is None):
        if isinstance(a, ue.PlayerStart):
            a.set_actor_location_and_rotation(V(-200, Y, 100), ue.Rotator(yaw=0), False, True)
        elif isinstance(a, ue.NavMeshBoundsVolume):
            a.set_actor_location(V(3600, 0, 100), False, True)
            _, ext = a.get_actor_bounds(False)
            s = a.get_actor_scale3d()
            a.set_actor_scale3d(V(s.x * 5100 / ext.x, s.y * 1200 / ext.y, s.z * 500 / ext.z))
        elif isinstance(a, ue.RecastNavMesh):
            a.set_editor_property("runtime_generation", ue.RuntimeGenerationType.DYNAMIC)
        elif not isinstance(a, (ue.WorldSettings, ue.LevelScriptActor)):
            assert ACTORS.destroy_actor(a)
    light_camp()
    room("A", 1100, 2400, 800, 800)
    room("B", 3500, 2400, 800, 800)
    room("Gateway", 5900, 1200, 1200, 1120)
    for label, x, span in GATES:
        door(label, x, span)
    for i, x in ((0, 1100), (1, 1100), (2, 3500), (3, 5900), (5, 7100)):
        place(ART[i], "Passage." + str(i), x)
    assert LEVEL.save_current_level()


def mock():
    assert LEVEL.new_level(MOCK)
    settings().set_editor_property("default_game_mode", None)
    room("Mock", 7100, 1200, 1200, 1120)
    box("Mock.End", 8280, Y, 150, 40, 1120, 300)
    place(ART[4], "Passage.4", 7100)
    assert LEVEL.save_current_level()


GATES = (("Entry", 1100, 800), ("Midpoint", 3500, 800), ("Rear", 5900, 1120), ("Front", 7100, 1120))
ENTRANCE = blueprint("BP_ExpeditionEntrance", ue.GirlSaviorExpeditionEntrance)
ART = [blueprint("BP_" + name, ue.GirlSaviorPassageArt, i) for i, name in enumerate(
    ("GatheringArch", "PassageCamp", "PassageAbyss", "ExpeditionGateway", "MockArrival", "GatewayFront"))]
for package, build in ((CAMP, camp), (MOCK, mock), (WORLD, persistent)):
    if not ASSETS.does_asset_exist(package):
        build()
    assert LEVEL.load_level(package)
    current = actors()
    starts = [a for a in current.values() if isinstance(a, ue.PlayerStart)]
    assert len(starts) == int(package == WORLD)
    assert settings().get_editor_property("default_game_mode") == (ue.GirlSaviorSeamlessGameMode.static_class() if package == WORLD else None)
    for a in current.values():
        if isinstance(a, ue.GirlSaviorPassageArt):
            assert a.get_editor_property("section_index") == int(a.get_actor_label().split(".")[1])
    if package == CAMP:
        table = current["ExpeditionTable"]
        assert table.get_editor_property("catalog").get_name() == "DA_CampPrototype"
        assert table.get_editor_property("living_shelter_site") == current["LivingShelterSite"]
        assert str(current["Gathering"].get_editor_property("door_id")) == "ResourceGathering.Weapon"
        assert current["Gathering"].get_actor_location() == V(1100, Y, 0)
    if package == WORLD:
        if "Camp_KeyLight" not in current:
            light_camp()
            assert LEVEL.save_current_level()
            current = actors()
        assert sum(isinstance(a, ue.DirectionalLight) for a in current.values()) == 1
        for label, x, span in GATES:
            assert current[label].bounds.get_unscaled_box_extent() == V(20, 170, 150)
            assert current[label].get_actor_location() == V(x, Y, 150)
            assert not current[label].get_editor_property("starts_open")
        for label, x, length, width in (("A", 2300, 2400, 800), ("B", 4700, 2400, 800), ("Gateway", 6500, 1200, 1200)):
            floor = current[label + ".Floor"]
            assert floor.get_actor_bounds(False) == (V(x, Y, -20), V(length / 2, width / 2, 20))
            assert str(floor.static_mesh_component.get_collision_profile_name()) == "BlockAll"
    ue.log("WORLD56 VERIFIED " + package)
