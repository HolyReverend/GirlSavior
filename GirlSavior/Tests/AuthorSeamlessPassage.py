"""Create the Development-only Step 54A fixture, or verify its saved packages."""
import unreal as ue

LEVELS = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
ASSETS = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
MAP = "/Game/Maps/TestMaps/SeamlessPassageProof"
SOURCE = "/Game/Maps/TestMaps/ExpeditionRoomConnections"
V = ue.Vector
CUBE = ue.load_asset("/Engine/BasicShapes/Cube")
STONE = ue.load_asset("/Game/Art/Materials/Camp/M_CampStone")
WOOD = ue.load_asset("/Game/Art/Materials/Camp/M_CampWood")
EARTH = ue.load_asset("/Game/Art/Materials/Camp/M_CampEarth")


def only(cls):
    actor, = [a for a in ACTORS.get_all_level_actors() if isinstance(a, cls)]
    return actor


def place(cls, label, distance, y, z, group, yaw=0):
    actor = ACTORS.spawn_actor_from_class(cls, V(-distance, y, z), ue.Rotator(yaw=yaw))
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [group, label])
    return actor


def block(group, label, distance, y, z, length, width, height, material=STONE):
    actor = place(ue.StaticMeshActor, label, distance, y, z, group)
    mesh = actor.static_mesh_component
    mesh.set_mobility(ue.ComponentMobility.MOVABLE)
    mesh.set_static_mesh(CUBE)
    mesh.set_material(0, material)
    actor.set_actor_scale3d(V(length / 100, width / 100, height / 100))
    mesh.set_collision_profile_name("BlockAll")
    if group == "Route" or group == "Fault":
        mesh.set_collision_enabled(ue.CollisionEnabled.NO_COLLISION)
        actor.set_actor_hidden_in_game(True)
    return actor


def room(group, name, begin, end, outer_width, clear_width, material):
    centre = (begin + end) / 2
    block(group, name + ".Floor", centre, 0, -20, end - begin, outer_width, 40, material)
    for sign, side in ((-1, "Left"), (1, "Right")):
        block(group, name + "." + side, centre, sign * (clear_width / 2 + 20), 125,
              end - begin, 40, 250)
    for key, distance, yaw in (("Back", begin, 0), ("Out", end, 180)):
        place(ue.TargetPoint, name + "." + key, distance, 0, 0, group, yaw)


def frame(group, name, distance, span, gate=False):
    for sign, side in ((-1, "Left"), (1, "Right")):
        block(group, name + ".Frame" + side, distance, sign * (span + 340) / 4, 150,
              40, (span - 340) / 2, 300, WOOD)
    if gate:
        door = place(ue.GirlSaviorCombatDoor, name, distance, 0, 150, group)
        door.set_editor_property("starts_open", name == "Midpoint")
        door.visual.set_material(0, WOOD)


def build():
    assert all((CUBE, STONE, WOOD, EARTH))
    assert LEVELS.new_level_from_template(MAP, SOURCE)
    start, nav, recast = only(ue.PlayerStart), only(ue.NavMeshBoundsVolume), only(ue.RecastNavMesh)
    keep = (start, nav, recast)
    for actor in sorted(ACTORS.get_all_level_actors(), key=lambda a: a.get_attach_parent_actor() is None):
        if actor not in keep and not isinstance(actor, (ue.WorldSettings, ue.LevelScriptActor,
                                                        ue.PostProcessVolume, ue.DirectionalLight, ue.SkyLight)):
            assert ACTORS.destroy_actor(actor), actor
    start.set_actor_location(V(500, 0, 90), False, True)
    nav.set_actor_location(V(-3000, 0, 100), False, True)
    _, extent = nav.get_actor_bounds(False)
    scale = nav.get_actor_scale3d()
    nav.set_actor_scale3d(V(scale.x * 4700 / extent.x, scale.y * 1000 / extent.y, scale.z * 500 / extent.z))
    recast.set_editor_property("runtime_generation", ue.RuntimeGenerationType.DYNAMIC)
    room("Camp", "Camp", -1200, 0, 1200, 1120, EARTH)
    block("Camp", "Camp.End", -1180, 0, 150, 40, 1120, 300)
    frame("Tunnel", "Entry", 0, 1120)
    room("Tunnel", "A", 0, 2400, 800, 800, EARTH)
    frame("Tunnel", "Midpoint", 2400, 800, True)
    room("Tunnel", "B", 2400, 4800, 800, 800, STONE)
    room("Resident", "Gateway", 4800, 6000, 1200, 1120, EARTH)
    frame("Resident", "Rear", 4800, 1120, True)
    frame("Resident", "Front", 6000, 1120, True)
    room("Route", "Prior", 3600, 4800, 880, 800, STONE)
    block("Route", "Prior.End", 3620, 0, 150, 40, 800, 300)
    room("Route", "Next", 6000, 7200, 1200, 1120, STONE)
    block("Route", "Next.End", 7180, 0, 150, 40, 1120, 300)
    block("Fault", "BlockedSocket", 4600, 0, 125, 40, 340, 250)
    assert LEVELS.save_current_level()


def verify():
    assert LEVELS.load_level(MAP)
    assert abs(only(ue.PlayerStart).get_actor_location().x - 500) < 0.1
    assert only(ue.RecastNavMesh).get_editor_property("runtime_generation") == ue.RuntimeGenerationType.DYNAMIC
    center, extent = only(ue.NavMeshBoundsVolume).get_actor_bounds(False)
    assert center.x - extent.x < -7200 and center.x + extent.x > 1200
    actors = {a.get_actor_label(): a for a in ACTORS.get_all_level_actors()}
    for name, distance in (("Midpoint", 2400), ("Rear", 4800), ("Front", 6000)):
        gate = actors[name]
        assert gate.bounds.get_unscaled_box_extent() == V(20, 170, 150)
        assert gate.get_actor_location() == V(-distance, 0, 150)
        assert gate.get_editor_property("starts_open") == (name == "Midpoint")
    centres = {"Camp": 600, "A": -1200, "B": -3600, "Gateway": -5400, "Prior": -4200, "Next": -6600}
    for name, length, width in (("A", 2400, 800), ("B", 2400, 800), ("Gateway", 1200, 1200),
                                ("Prior", 1200, 880), ("Next", 1200, 1200), ("Camp", 1200, 1200)):
        floor = actors[name + ".Floor"]
        center, extent = floor.get_actor_bounds(False)
        assert center == V(centres[name], 0, -20)
        assert abs(extent.x * 2 - length) < 0.1 and abs(extent.y * 2 - width) < 0.1
        assert abs(center.z + extent.z) < 0.1
        mesh = floor.static_mesh_component
        if name not in ("Prior", "Next"):
            assert str(mesh.get_collision_profile_name()) == "BlockAll"
        assert mesh.get_collision_enabled() == (ue.CollisionEnabled.NO_COLLISION if name in ("Prior", "Next")
                                                else ue.CollisionEnabled.QUERY_AND_PHYSICS)
        for key, sign in (("Back", 1), ("Out", -1)):
            socket = actors[name + "." + key]
            assert socket.get_actor_location() == V(center.x + sign * extent.x, 0, 0)
            assert sign * socket.get_actor_forward_vector().x > 0.999
    ue.log("PASSAGE54 SAVED MAP VERIFIED " + MAP)


if not ASSETS.does_asset_exist(MAP):
    build()
verify()
