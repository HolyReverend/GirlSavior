"""Author the streamed Camp shell. Rebuild movement hulls for three square rooms, retaining quest bindings."""
import unreal as ue

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)


def open_map(name):
    assert levels.load_level("/Game/Maps/" + name)
    return {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}


world = open_map("SeamlessWorld")
removed = False
for label, cls in (("Camp_KeyLight", ue.DirectionalLight), ("Camp_Ambient", ue.SkyLight),
                   ("Camp_SkyAtmosphere", ue.SkyAtmosphere)):
    if label in world:
        assert isinstance(world[label], cls)
        assert actors.destroy_actor(world[label])
        removed = True
if removed:
    assert levels.save_current_level()

camp = open_map("SeamlessCamp")
for name, actor in list(camp.items()):
    if name.startswith(("Camp_Floor", "Perimeter_", "Arrival_Path", "Halls.", "Camp.Hall.", "Camp.Hull.")):
        assert isinstance(actor, (ue.StaticMeshActor, ue.GirlSaviorExpeditionEntrance, ue.PointLight))
        assert actors.destroy_actor(actor)
        del camp[name]

cube = ue.load_asset("/Engine/BasicShapes/Cube")
entry = ue.get_editor_subsystem(ue.EditorAssetSubsystem).load_blueprint_class(
    "/Game/Blueprints/Expeditions/Passages/BP_ExpeditionEntrance")


def hull(name, x, y, z, sx, sy, sz):
    actor = actors.spawn_actor_from_class(ue.StaticMeshActor, ue.Vector(x, y, z))
    actor.set_actor_label("Camp.Hull." + name)
    mesh = actor.static_mesh_component
    mesh.set_mobility(ue.ComponentMobility.MOVABLE)
    mesh.set_static_mesh(cube)
    mesh.set_collision_profile_name("BlockAll")
    mesh.set_editor_property("visible", False)
    mesh.set_editor_property("cast_shadow", False)
    actor.set_actor_scale3d(ue.Vector(sx/100, sy/100, sz/100))


hull("Centre", 0, 0, -25, 2400, 2400, 50)
hull("Left", 2100, 0, -25, 1800, 1800, 50)
hull("Right", 0, 2100, -25, 1800, 1800, 50)
for axis in ("X", "Y"):
    def wall(key, plane, centre, span):
        if axis == "X":
            hull(axis + key, plane, centre, 125, 70, span, 250)
        else:
            hull(axis + key, centre, plane, 125, span, 70, 250)

    wall("Back", -1200, 0, 2400)
    wall("Side", -900, 2100, 1800)
    for sign in (-1, 1):
        wall("Shared" + str(sign), 1200, sign * 700, 1000)
        wall("Outer" + str(sign), 3000, sign * 535, 730)
        wall("Inner" + str(sign), 900, 2100 + sign * 535, 730)

for mission, mode, x, y, yaw in (
        ("Rescue.Liora", "HEROINE_RESCUE", 3000, 0, 0),
        ("Hunt.Stonebreaker", "HUNT", 2100, 900, 90),
        ("WeaponSearch.Shotgun", "WEAPON", 900, 2100, 0),
        ("Reconnaissance.Borderland", "RECONNAISSANCE", 0, 3000, 90)):
    door = actors.spawn_actor_from_class(entry, ue.Vector(x, y, 0), ue.Rotator(yaw=yaw))
    door.set_actor_label("Halls." + mission)
    door.set_editor_property("door_id", mission)
    door.set_editor_property("mission_id", mission)
    door.set_editor_property("mode", getattr(ue.GirlSaviorExpeditionResultRunType, mode))
    door.set_editor_property("region_id", "Abyss.Start")


def place(name, cls, position):
    actor = camp.get(name)
    if not actor:
        actor = actors.spawn_actor_from_class(cls, ue.Vector(*position))
        actor.set_actor_label(name)
    assert isinstance(actor, cls)
    actor.set_actor_location(ue.Vector(*position), False, True)
    return actor


# Overlap ten cm inside the shared masonry. Edge-only polygon unions can leave a seam.
for label, x, y, hx, hy in (("Camp_CameraBounds", 0, 0, 1200, 1200),
                          ("Camp.CameraLeft", 2095, 0, 905, 900), ("Camp.CameraRight", 0, 2095, 900, 905)):
    bounds = place(label, ue.GirlSaviorCameraRoomBounds, (x, y, 0))
    bounds.set_actor_scale3d(ue.Vector(1, 1, 1))
    bounds.membership_box.modify()
    bounds.membership_box.set_box_extent(ue.Vector(hx, hy, 300), False)

platform = place("Camp.Platform", ue.GirlSaviorCampPlatform, (0, 0, 0))
platform.set_editor_property("weathering_seed", 7001)


def light(name, position, color, lumens, radius, shadows=False):
    source = place(name, ue.PointLight, position).get_component_by_class(ue.PointLightComponent)
    source.set_mobility(ue.ComponentMobility.MOVABLE)
    source.set_editor_property("intensity_units", ue.LightUnits.LUMENS)
    source.set_editor_property("intensity", lumens)
    source.set_editor_property("attenuation_radius", radius)
    source.set_editor_property("light_color", ue.Color(r=color[0], g=color[1], b=color[2], a=255))
    source.set_editor_property("source_radius", 28)
    source.set_editor_property("cast_shadows", shadows)


# Only the hearth casts shadows. Local pools stop at the entrance and unload with the Camp.
light("Campfire_EmberLight", (20, 60, 127), (255, 147, 63), 850, 1020, True)
light("Camp.Vault", (-120, 55, 645), (152, 159, 228), 350, 1500)
light("Camp.Arcade", (660, 610, 245), (241, 150, 88), 180, 810)
for side, x, y in (("Left", 2100, 0), ("Right", 0, 2100)):
    light("Camp.Hall." + side, (x, y, 510), (159, 147, 213), 480, 1520)
    for axis, dx, dy in (("X", 615, 0), ("Y", 0, 615)):
        light("Camp.Hall." + side + axis, (x+dx, y+dy, 225), (255, 155, 83), 120, 690)
    light("Camp.Hall." + side + "Return", (x*.57, y*.57, 245), (255, 166, 100), 290, 810)

# Exposure is evaluated at the isometric camera, about 15.5 m behind the pawn on both axes.
# Fade back to the ordinary view before the mission thresholds.
volume = place("Camp.HearthExposure", ue.PostProcessVolume, (-815, -815, 1400))
volume.set_actor_scale3d(ue.Vector(20.5, 20.5, 9))
volume.set_editor_property("unbound", False)
volume.set_editor_property("blend_radius", 720)
settings = volume.get_editor_property("settings")
settings.set_editor_property("override_auto_exposure_bias", True)
settings.set_editor_property("auto_exposure_bias", -1.25)
volume.set_editor_property("settings", settings)
_, extent = volume.get_actor_bounds(False)
ue.log(f"Camp exposure extent {extent}")
assert 2000 < extent.x < 2100 and 2000 < extent.y < 2100
assert levels.save_current_level()
ue.log("Camp70 authored platform and local lights")

assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
recon = ue.load_asset("/Game/Data/DataAssets/Expeditions/DA_Expedition_ReconnaissanceBorderland")
survey = recon.get_editor_property("reconnaissance")
survey.set_editor_property("target_region_id", "None")
survey.set_editor_property("map_find_instance_id", "None")
recon.set_editor_property("reconnaissance", survey)
assert assets.save_loaded_asset(recon, only_if_is_dirty=False)
