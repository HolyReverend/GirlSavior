"""Read back Step 62 campaign assets in a dedicated Unreal Python commandlet."""
import unreal as ue

MAPS = "/Game/Maps/"
MENU = MAPS + "MainMenu"
WORLD = MAPS + "SeamlessWorld"
CAMP = MAPS + "SeamlessCamp"
CATALOG = "/Game/Data/DataAssets/Expeditions/DA_ExpeditionCatalog"
ENTRANCE = "/Game/Blueprints/Expeditions/Passages/BP_ExpeditionEntrance"
ROSTER = (
    ("Rescue.Ida", "HEROINE_RESCUE", "Ida"),
    ("Rescue.Saira", "HEROINE_RESCUE", "Saira"),
    ("Rescue.Liora", "HEROINE_RESCUE", "Liora"),
    ("Hunt.Stonebreaker", "HUNT", "Hunt"),
    ("Reconnaissance.Borderland", "RECONNAISSANCE", "Recon"),
    ("ResourceGathering.Weapon", "RESOURCE_GATHERING", "Gathering"),
    ("ResourceGathering.Borderland", "RESOURCE_GATHERING", "Borderland"),
    ("WeaponSearch.Shotgun", "WEAPON", "Vault"),
    ("WeaponSearch.AssaultRifle", "WEAPON", "Guardroom"),
)


def require(condition, detail):
    if not condition:
        raise RuntimeError(detail)


def only(actors, predicate, description):
    matches = [actor for actor in actors if predicate(actor)]
    require(len(matches) == 1, f"{description}: expected one actor, found {len(matches)}")
    return matches[0]


def check():
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
    editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
    registry = ue.AssetRegistryHelpers.get_asset_registry()

    def reopen(package):
        require(levels.load_level(package), f"Could not load {package}")
        world = editor.get_editor_world()
        require(world.get_path_name().split(".")[0] == package, f"Unexpected loaded world for {package}")
        saved = actors.get_all_level_actors()
        ue.log(f"GS62 WORLD {package} actors={len(saved)}")
        return world.get_world_settings().get_editor_property("default_game_mode"), saved

    def native_parent(package, expected):
        data = assets.find_asset_data(package)
        parent = data.get_tag_value("NativeParentClass") or data.get_tag_value("NativeParentClassPath")
        expected_path = "/Script/GirlSavior." + expected
        require(parent and expected_path in str(parent), f"{package}: native parent {parent}, expected {expected_path}")
        require(assets.load_blueprint_class(package), f"{package}: generated class failed to load")
        ue.log(f"GS62 BLUEPRINT {package} {parent}")

    catalog = ue.load_asset(CATALOG)
    require(catalog, f"Missing {CATALOG}")
    definitions = catalog.get_editor_property("expeditions")
    require(all(definitions), "Null expedition definition")
    by_mission = {str(d.get_editor_property("mission_id")): d for d in definitions}
    require(len(definitions) == len(by_mission) == len(ROSTER), "Wrong mission count or duplicate mission ID")
    require(set(by_mission) == {row[0] for row in ROSTER}, "Wrong mission ID roster")

    blueprints = {
        ENTRANCE: "GirlSaviorExpeditionEntrance",
        "/Game/Blueprints/Camp/BP_CampPlayerController": "GirlSaviorCampPlayerController",
        "/Game/Blueprints/Core/BP_PlayerController": "GirlSaviorPlayerController",
        "/Game/Blueprints/Combat/BP_CombatCharacter": "GirlSaviorCharacter",
        "/Game/Blueprints/Characters/BP_Character": "GirlSaviorCharacter",
    }
    for package, parent in blueprints.items():
        native_parent(package, parent)
    menu_mode, _ = reopen(MENU)
    require(menu_mode == ue.GirlSaviorMainMenuGameMode.static_class(), "Wrong MainMenu game mode")

    mode, saved = reopen(WORLD)
    daylight = (ue.DirectionalLight, ue.SkyLight, ue.SkyAtmosphere)
    require(not any(isinstance(a, daylight) for a in saved), "Daylight leaks into the persistent world")
    require(mode == ue.GirlSaviorSeamlessGameMode.static_class(), "Wrong SeamlessWorld game mode")
    spawn = only(saved, lambda a: isinstance(a, ue.PlayerStart), "SeamlessWorld PlayerStart")
    nav = only(saved, lambda a: isinstance(a, ue.NavMeshBoundsVolume), "Persistent navigation bounds")
    recast = only(saved, lambda a: isinstance(a, ue.RecastNavMesh), "Persistent Recast")
    require(recast.get_editor_property("runtime_generation") == ue.RuntimeGenerationType.DYNAMIC,
            "Persistent Recast must generate dynamically")
    nav_center, nav_extent = nav.get_actor_bounds(False)

    def inside_nav(actor):
        offset = actor.get_actor_location() - nav_center
        return all(abs(getattr(offset, axis)) < getattr(nav_extent, axis) for axis in ("x", "y", "z"))

    require(inside_nav(spawn), "Persistent PlayerStart lies outside navigation bounds")
    ue.log(f"GS62 NAV center={nav_center} extent={nav_extent}")

    mode, saved = reopen(CAMP)
    require(not any(isinstance(a, daylight) for a in saved), "Unexpected daylight in Camp")
    camera_rooms = [a for a in saved if isinstance(a, ue.GirlSaviorCameraRoomBounds)]
    require(len(camera_rooms) == 3, "Unexpected Camp framing bounds")
    for x, y, hx, hy in ((0, 0, 1200, 1200), (2095, 0, 905, 900), (0, 2095, 900, 905)):
        camera = only(camera_rooms, lambda a: a.get_actor_location() == ue.Vector(x, y, 0), "Camp camera bounds")
        require(camera.membership_box.get_scaled_box_extent() == ue.Vector(hx, hy, 300),
                "Camera must use the full outer footprint of all three rooms")
    platform = only(saved, lambda a: isinstance(a, ue.GirlSaviorCampPlatform), "Camp platform")
    require(platform.get_actor_location().is_nearly_zero(), "Camp platform moved away from its collision")
    parts = platform.get_components_by_class(ue.ProceduralMeshComponent)
    require(len(parts) == 3 and sorted(p.get_num_sections() for p in parts) == [1, 3, 9] and all(p.get_material(i) for p in parts for i in range(p.get_num_sections())),
            "Camp paving or masonry missing from saved platform")
    for part in parts:
        for index in range(1, min(5, part.get_num_sections())):
            require(part.get_material(index).get_name() == "M_CampMasonry", "Missing Camp cutaway material")
    lights = [a for a in saved if isinstance(a, ue.PointLight)]
    hearth = only(lights, lambda a: a.get_actor_label() == "Campfire_EmberLight", "Campfire light")
    color = hearth.get_component_by_class(ue.PointLightComponent).get_editor_property("light_color")
    require(color.r > color.g > color.b, "Reversed Campfire light channels")
    exposure = only(saved, lambda a: a.get_actor_label() == "Camp.HearthExposure", "Camp exposure")
    center, extent = exposure.get_actor_bounds(False)
    settings = exposure.get_editor_property("settings")
    require(not exposure.get_editor_property("unbound") and settings.get_editor_property("override_auto_exposure_bias")
            and settings.get_editor_property("auto_exposure_bias") < 0 and extent.x > 2000
            and center.x + extent.x + exposure.get_editor_property("blend_radius") < 2100,
            "Camp exposure must end inside the first gallery")
    require({"Camp.ChestBounce", "Camp.BenchBounce", "Camp.SailBounce"}.issubset(
        a.get_actor_label() for a in lights), "Missing Camp work area fills")
    require(len(lights) == 14 and all(a.get_component_by_class(ue.PointLightComponent)
            .get_editor_property("intensity") > 0 for a in lights), "Missing local Camp lighting")
    hulls = [a for a in saved if a.get_actor_label().startswith("Camp.Hull.")]
    require(len(hulls) == 19, "Expected three floors and sixteen walls")
    for hull in hulls:
        mesh = hull.static_mesh_component
        require(not mesh.get_editor_property("visible") and not mesh.get_editor_property("cast_shadow")
                and hull.get_actor_enable_collision() and mesh.is_query_collision_enabled()
                and mesh.get_collision_response_to_channel(ue.CollisionChannel.ECC_PAWN) == ue.CollisionResponseType.ECR_BLOCK,
                f"Incorrect collision hull {hull.get_actor_label()}")
    require(mode is None, "Camp streaming level overrides game mode")
    require(not any(isinstance(a, ue.PlayerStart) for a in saved), "Camp has a second PlayerStart")
    table = only(saved, lambda a: a.get_actor_label() == "ExpeditionTable", "Camp expedition table")
    landmarks = {a.get_actor_label() for a in saved if "CampObjectsV1" in
                 [str(tag) for tag in a.get_editor_property("tags")]}
    require(landmarks == {"ExpeditionTable", "LivingShelterSite", "Workshop Upgrade Station",
                          "Campfire Upgrade Station", "Campfire_EmberLight"}, "Incorrect Camp recipe owners")
    require(not any(isinstance(a, ue.StaticMeshActor) and a.get_actor_label().startswith(
        ("Table_", "Campfire_", "Workshop_", "Shelter_")) for a in saved), "Stale Camp blockout")
    table_catalog = table.get_editor_property("catalog")
    require(table_catalog and table_catalog.get_editor_property("expedition_catalog") == catalog,
            "Camp table is bound to the wrong catalog")
    shelter = only(saved, lambda a: a.get_actor_label() == "LivingShelterSite", "Camp living shelter")
    require(table.get_editor_property("living_shelter_site") == shelter, "Camp table lost its shelter binding")
    entrances = [a for a in saved if isinstance(a, ue.GirlSaviorExpeditionEntrance)]
    positions = {"Rescue.Liora": (3000, 0, 0), "Hunt.Stonebreaker": (2100, 900, 90),
                 "WeaponSearch.Shotgun": (900, 2100, 0), "Reconnaissance.Borderland": (0, 3000, 90)}
    require(len(entrances) == len(positions), "Wrong number of Camp entrances")
    for mission, mode_name, shell in ROSTER:
        if mission not in positions:
            continue
        x, y, yaw = positions[mission]
        anchor = only(entrances, lambda a: str(a.get_editor_property("door_id")) == mission, mission)
        require(str(anchor.get_editor_property("mission_id")) == mission, f"{mission}: wrong anchor mission")
        require(anchor.get_editor_property("mode") == getattr(ue.GirlSaviorExpeditionResultRunType, mode_name),
                f"{mission}: wrong anchor mode")
        require(anchor.get_actor_location() == ue.Vector(x, y, 0) and abs(anchor.get_actor_rotation().yaw - yaw) < .01 and
                inside_nav(anchor), f"{mission}: unexpected anchor location {anchor.get_actor_location()}")
        ue.log(f"GS62 ANCHOR {mission} {anchor.get_actor_location()}")

    roots = [MENU, WORLD, CAMP, CATALOG, *blueprints]
    for mission, _, shell in ROSTER:
        package = MAPS + "Passages/" + shell + "Shell"
        roots.append(package)
        mode, saved = reopen(package)
        require(mode is None, f"{package}: streaming shell overrides game mode")
        require(not any(isinstance(a, (ue.PlayerStart, ue.NavMeshBoundsVolume, ue.RecastNavMesh))
                        for a in saved), f"{package}: shell owns spawn or navigation")
        marker = only(saved, lambda a: isinstance(a, ue.GirlSaviorPassageMarker), f"{package} arrival")
        for prop, suffix in (("ward", "_SafePocket"), ("nav_exclusion", "_SafeNavExclusion"),
                             ("projectile_panel", "_SafeProjectilePanel")):
            target = only(saved, lambda a: a.get_actor_label().endswith(suffix), f"{package} {prop}")
            require(marker.get_editor_property(prop) == target, f"{package}: incorrect arrival {prop}")
        require(marker.get_editor_property("ward_relative_entry").translation == ue.Vector(0, 0, -5),
                f"{package}: wrong entry offset")
        encounter = only(saved, lambda a: a.get_actor_label().endswith("_Encounter"), f"{package} encounter")
        route = encounter.get_editor_property("expedition_route")
        require(route and str(route.get_editor_property("mission_id")) == mission,
                f"{package}: wrong encounter route")
        ue.log(f"GS62 ROUTE {mission} source={by_mission[mission].get_path_name()} actor={route.get_path_name()}")

    registry.wait_for_completion()
    options = ue.AssetRegistryDependencyOptions(include_soft_package_references=True,
                                                include_hard_package_references=True,
                                                include_searchable_names=False,
                                                include_soft_management_references=False,
                                                include_hard_management_references=False)
    identities = set()
    seen = set()
    pending = [(root, None) for root in roots]
    while pending:
        package, referencer = pending.pop()
        if package in seen:
            continue
        seen.add(package)
        if package.startswith("/Game/Maps/TestMaps/") and package.endswith("Generated"):
            catalog_refs = [str(ref) for ref in registry.get_referencers(package, options) or []
                            if str(ref).startswith("/Game/Data/DataAssets/Expeditions/DA_Expedition_")]
            require(catalog_refs, f"Unowned generated world dependency {package}")
            for ref in catalog_refs:
                assembly = ue.load_asset(ref).get_editor_property("launch_policy").generation
                saved_world = assembly.get_editor_property("destination_map")
                require(saved_world and saved_world.get_path_name().split(".")[0] == package,
                        f"Assembly {ref} points at a different world than {package}")
                ue.log(f"GS62 IDENTITY {package} catalog={ref}")
            identities.add(package)
        require(not package.startswith(("/Game/DeveloperExpeditions/", "/Game/Archive/")),
                f"Production dependency {package} referenced by {referencer}")
        require(registry.get_assets_by_package_name(package, include_only_on_disk_assets=True),
                f"Missing saved dependency {package} referenced by {referencer}")
        pending.extend((str(dep), package) for dep in registry.get_dependencies(package, options) or []
                       if str(dep).startswith("/Game/"))
    require(len(identities) == 9, f"Expected nine generated world identities, found {identities}")
    ue.log(f"GS62 SAVED WORLDS PASS project_dependencies={len(seen)}")


if __name__ == "__main__":
    check()
