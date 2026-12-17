"""Create streaming shells and the seven stable Camp thresholds, then verify from disk."""
import unreal as u

levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
assets = u.get_editor_subsystem(u.EditorAssetSubsystem)
editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
V = u.Vector
CAMP = "/Game/Maps/SeamlessCamp"
catalog = u.load_asset("/Game/Data/DataAssets/Expeditions/DA_ExpeditionCatalog")
missions = {str(d.get_editor_property("mission_id")): d for d in catalog.get_editor_property("expeditions")}
roster = [
    ("Rescue.Liora", "HEROINE_RESCUE", "Liora", "RescueLiora"),
    ("Hunt.Stonebreaker", "HUNT", "Hunt", "HuntStonebreaker"),
    ("Reconnaissance.Borderland", "RECONNAISSANCE", "Recon", "ReconnaissanceBorderland"),
    ("ResourceGathering.Weapon", "RESOURCE_GATHERING", "Gathering", "ResourceGathering"),
    ("ResourceGathering.Borderland", "RESOURCE_GATHERING", "Borderland", "ResourceGatheringBorderland"),
    ("WeaponSearch.Shotgun", "WEAPON", "Vault", "SupplyVault"),
    ("WeaponSearch.AssaultRifle", "WEAPON", "Guardroom", "AbandonedGuardroom"),
]
assert len(catalog.get_editor_property("expeditions")) == len(missions) == 7
assert set(missions) == {row[0] for row in roster}


def all_actors():
    return actors.get_all_level_actors()


def one(suffix):
    result = [a for a in all_actors() if a.get_actor_label().endswith(suffix)]
    assert len(result) == 1, (suffix, result)
    return result[0]


def create_shell(path, template):
    assert levels.new_level_from_template(path, "/Game/Maps/TestMaps/" + template + "Generated")
    editor.get_editor_world().get_world_settings().set_editor_property("default_game_mode", None)
    spawn = one("_PlayerStart")
    ward = one("_SafePocket")
    marker = actors.spawn_actor_from_class(u.GirlSaviorPassageMarker, spawn.get_actor_location(), spawn.get_actor_rotation())
    marker.set_actor_label("PassageArrival")
    marker.set_editor_property("ward", ward)
    marker.set_editor_property("ward_relative_entry", u.MathLibrary.make_relative_transform(
        spawn.get_actor_transform(), ward.get_actor_transform()))
    marker.set_editor_property("nav_exclusion", one("_SafeNavExclusion"))
    marker.set_editor_property("projectile_panel", one("_SafeProjectilePanel"))
    for actor in all_actors():
        if isinstance(actor, (u.PlayerStart, u.DirectionalLight, u.SkyLight, u.PostProcessVolume,
                              u.RecastNavMesh, u.NavMeshBoundsVolume)) or "holding" in actor.get_actor_label().lower():
            assert actors.destroy_actor(actor)
    assert levels.save_current_level()


for mission, mode, shell, source in roster:
    target = "/Game/Maps/Passages/" + shell + "Shell"
    if not assets.does_asset_exist(target):
        create_shell(target, source)
    assert levels.load_level(target)
    assert not any(isinstance(a, (u.PlayerStart, u.NavMeshBoundsVolume)) for a in all_actors())
    marker, = [a for a in all_actors() if isinstance(a, u.GirlSaviorPassageMarker)]
    for prop, label in (("ward", "_SafePocket"), ("nav_exclusion", "_SafeNavExclusion"),
                        ("projectile_panel", "_SafeProjectilePanel")):
        assert marker.get_editor_property(prop) == one(label)
    encounter = one("_Encounter")
    route = encounter.get_editor_property("expedition_route")
    assert str(route.get_editor_property("mission_id")) == mission
    assert marker.get_editor_property("ward_relative_entry").translation == V(0, 0, -5)
    u.log(f"GS60 shell {mission} {target} {len(all_actors())} actors")

assert levels.load_level(CAMP)
entry_class = assets.load_blueprint_class("/Game/Blueprints/Expeditions/Passages/BP_ExpeditionEntrance")
assert entry_class
cube = u.load_asset("/Engine/BasicShapes/Cube")
material = u.load_asset("/Game/Art/Materials/Camp/M_CampStone")


def box(label, x, y, z, length, width, height):
    a = actors.spawn_actor_from_class(u.StaticMeshActor, V(x, y, z))
    a.set_actor_label(label)
    a.static_mesh_component.set_mobility(u.ComponentMobility.MOVABLE)
    a.static_mesh_component.set_static_mesh(cube)
    a.static_mesh_component.set_material(0, material)
    a.static_mesh_component.set_collision_profile_name("BlockAll")
    a.set_actor_scale3d(V(length/100, width/100, height/100))


if not any(a.get_actor_label() == "Halls.Floor" for a in all_actors()):
    for a in all_actors():
        if a.get_actor_label().startswith("Perimeter.Wing") or isinstance(a, u.GirlSaviorExpeditionEntrance):
            assert actors.destroy_actor(a)
    box("Halls.Floor",1950,245,-25,1700,7700,50)
    for i, (start,end) in enumerate(((-3605,-800),(800,4095))):
        box(f"Halls.Back{i}",1100,(start+end)/2,50,32,end-start,100)
    for i,y in enumerate((-3605,4095)):
        box(f"Halls.Side{i}",1950,y,50,1700,32,100)
    for i, (mission, mode, shell, _) in enumerate(roster):
        y = 245 + (i-3)*1100
        a = actors.spawn_actor_from_class(entry_class, V(2800,y,0))
        a.set_actor_label("Halls."+shell)
        a.set_editor_property("door_id", mission)
        a.set_editor_property("mission_id", mission)
        a.set_editor_property("mode", getattr(u.GirlSaviorExpeditionResultRunType, mode))
        a.set_editor_property("region_id", "Abyss.Borderland" if shell == "Borderland" else "Abyss.Start")
        for side in (-1,1):
            box(f"Halls.Wing{i}.{side}",2800,y+475*side,100,40,150,200)
    for i in (0,1,2,4):
        box(f"Halls.Divider{i}",2510,795+(i-3)*1100,45,580,40,90)
    assert levels.save_current_level()
assert levels.load_level(CAMP)
entries = [a for a in all_actors() if isinstance(a,u.GirlSaviorExpeditionEntrance)]
assert len(entries)==7
for i,(mission,mode,shell,_) in enumerate(roster):
    a, = [a for a in entries if str(a.get_editor_property("mission_id")) == mission]
    assert str(a.get_editor_property("door_id")) == mission
    assert a.get_editor_property("mode") == getattr(u.GirlSaviorExpeditionResultRunType,mode)
    assert a.get_actor_location()==V(2800,245+(i-3)*1100,0)
    u.log(f"GS60 door {mission} {a.get_actor_location()}")
assert one("ExpeditionTable").get_editor_property("catalog").get_editor_property("expedition_catalog")==catalog
u.log("GS60 verified 5 directions, 7 anchors and 7 shells")
