"""Author, reread, or activate one region of the Step 29 Gathering content."""

import json
import os
from pathlib import Path


DATA_ROOT = "/Game/Data/DataAssets/Expeditions"
MODULE_ROOT = "/Game/Blueprints/Expeditions/Rooms"
WAVE_ROOT = "/Game/Data/DataAssets/Combat"
REGIONS = {
    "Starting": ("ResourceGathering", "ResourceGathering.Weapon", "Abyss.Start"),
    "Borderland": ("ResourceGatheringBorderland", "ResourceGathering.Borderland", "Abyss.Borderland"),
}
OBJECTIVE = "ResourceGathering.OpenMarkedCaches"
EARLY_CACHE, SHARED_CACHE = "ResourceGathering.Cache.Early", "ResourceGathering.Cache.Shared"
GRID_CELLS = 12
HOLDING_CENTER = (-18000, 0, 0)
CUE_STAGING_Z = -14000
TEMPLATES = {
    "End": {(1, 0)},
    "Straight": {(-1, 0), (1, 0)},
    "Turn": {(-1, 0), (0, 1)},
    "Junction": {(-1, 0), (0, 1), (1, 0)},
}
SAFE_LABELS = ("SupplyVault_SafePocket", "SupplyVault_PlayerStart", "SupplyVault_SafeNavExclusion",
               "SupplyVault_SafeProjectilePanel")
SHELL_LABELS = SAFE_LABELS + ("SupplyVault_Directional", "SupplyVault_SkyFill", "SupplyVault_FixedExposure",
                              "SupplyVault_NavBounds")


def room_id(name):
    return f"ResourceGathering.Generated.{name}"


def geometry(length, branch_direction):
    branch_rooms = 1 if length <= 10 else 2
    prefix_rooms = length - branch_rooms - 3
    prefix = ["Entry", "Approach", "ApproachPassage"]
    if prefix_rooms >= 6:
        prefix.append("EarlyApproach")
    if prefix_rooms == 7:
        prefix.append("EarlyPassage")
    prefix.extend(["EarlyHub", "Fork"])
    cells = {name: (index + 1 - len(prefix), 0) for index, name in enumerate(prefix)}
    quiet, risk = [], []
    for index in range(branch_rooms):
        quiet_name, risk_name = f"Quiet{index + 1}", f"Risk{index + 1}"
        quiet.append(quiet_name)
        risk.append(risk_name)
        cells[quiet_name] = (index, branch_direction)
        cells[risk_name] = (index + 1, 0)
    suffix = ["Merge", "SharedCache", "Final"]
    cells.update({name: (branch_rooms + index, branch_direction) for index, name in enumerate(suffix)})
    paths = (prefix + quiet + suffix, prefix + risk + suffix)
    return cells, paths


def template_for(openings):
    for name, template_openings in TEMPLATES.items():
        possible = template_openings
        for _ in range(4):
            if possible == openings:
                return name
            possible = {(-y, x) for x, y in possible}
    raise AssertionError(f"No room template matches {openings}")


def shape_data(length, direction):
    cells, paths = geometry(length, direction)
    assert len(set(cells.values())) == len(cells)
    assert all(len(path) == length and len(set(path)) == length for path in paths)
    assert all(path.index("EarlyHub") < path.index("Fork") for path in paths)
    assert all(path[-3:] == ["Merge", "SharedCache", "Final"] for path in paths)
    edges = list(dict.fromkeys(edge for path in paths for edge in zip(path, path[1:])))
    openings = {name: set() for name in cells}
    for first, second in edges:
        ax, ay = cells[first]
        bx, by = cells[second]
        dx, dy = bx - ax, by - ay
        assert abs(dx) + abs(dy) == 1, (first, second)
        openings[first].add((dx, dy))
        openings[second].add((-dx, -dy))
    templates = {name: template_for(sides) for name, sides in openings.items()}
    return cells, paths, edges, templates


def shape_name(length, direction):
    hemisphere = "North" if direction > 0 else "South"
    return f"ResourceGathering.Path{length}.{hemisphere}"


def slot_role(name):
    return {"Entry": "Start", "EarlyHub": "EarlyExit", "SharedCache": "ResourceCache", "Final": "FinalExit",
            "Risk1": "Risk", "Risk2": "Risk"}.get(name, name)


def template_id(name):
    return f"Rescue.Room.{name}"


def variant_id(role, template):
    return f"ResourceGathering.Variant.{role}.{template}"


def set_props(obj, **properties):
    for name, value in properties.items():
        obj.set_editor_property(name, value)


class GatheringAuthoring:
    def __init__(self, region_name):
        assert region_name in REGIONS, f"Unknown GS_STEP29_REGION: {region_name}"
        map_name, self.mission_id, self.region_id = REGIONS[region_name]
        self.region_name = region_name
        self.catalog_name = f"DA_ExpeditionAssembly_{map_name}"
        self.catalog_path = f"{DATA_ROOT}/{self.catalog_name}"
        self.definition_path = f"{DATA_ROOT}/DA_Expedition_{map_name}"
        self.source_map = f"/Game/Maps/TestMaps/{map_name}"
        self.shell_map = f"{self.source_map}Generated"

        import unreal

        self.ue = unreal
        self.assets = unreal.EditorAssetLibrary
        self.actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        self.levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.vector = unreal.Vector
        self.shapes = {(length, direction): shape_data(length, direction)
                       for length in range(9, 13) for direction in (1, -1)}

    def load_asset(self, path):
        asset = self.assets.load_asset(path)
        assert asset, path
        return asset

    @staticmethod
    def map_object_path(package_path):
        return f"{package_path}.{package_path.rsplit('/', 1)[-1]}"

    def load_level(self, path):
        assert self.levels.load_level(path, self.ue.LevelEditorUnsavedChangesPolicy.DISCARD), path
        world = self.editor.get_editor_world()
        assert world.get_path_name() == self.map_object_path(path)
        return world

    def only_actor(self, actor_type):
        matches = [actor for actor in self.actors.get_all_level_actors() if isinstance(actor, actor_type)]
        assert len(matches) == 1, actor_type
        return matches[0]

    def move(self, actor, destination):
        actor.set_actor_location(destination, False, False)
        assert (actor.get_actor_location() - destination).length() < 0.1, actor.get_actor_label()

    def move_group(self, anchor, companions, destination):
        delta = destination - anchor.get_actor_location()
        targets = [(actor, actor.get_actor_location() + delta) for actor in (anchor, *companions)]
        for actor, target in targets:
            self.move(actor, target)

    def add_tag(self, actor, tag):
        tags = list(actor.get_editor_property("tags"))
        if tag not in tuple(map(str, tags)):
            set_props(actor, tags=[*tags, self.ue.Name(tag)])

    def spawn(self, actor_type, label, position):
        actor = self.actors.spawn_actor_from_class(actor_type, position, self.ue.Rotator())
        assert actor, label
        actor.set_actor_label(label)
        return actor

    def spawn_box(self, label, center, dimensions):
        actor = self.spawn(self.ue.StaticMeshActor, f"Generated Gathering holding {label}", center)
        mesh = actor.static_mesh_component
        assert mesh.set_static_mesh(self.load_asset("/Engine/BasicShapes/Cube")), label
        actor.set_actor_scale3d(self.vector(*(length / 100 for length in dimensions)))
        mesh.set_collision_profile_name("BlockAll")
        mesh.set_collision_response_to_channel(self.ue.CollisionChannel.ECC_CAMERA_OCCLUSION,
                                               self.ue.CollisionResponseType.ECR_IGNORE)

    def create_shell(self):
        ue, v = self.ue, self.vector
        if self.assets.does_asset_exist(self.shell_map):
            world = self.load_level(self.shell_map)
        else:
            assert self.levels.new_level_from_template(self.shell_map, self.source_map), self.shell_map
            world = self.editor.get_editor_world()
        assert world.get_path_name() == self.map_object_path(self.shell_map)
        route = self.only_actor(ue.GirlSaviorExpeditionRoute)
        assert str(route.mission_id) == self.mission_id
        self.check_local_payload(world, route)
        actors = self.actors.get_all_level_actors()
        labels = {actor.get_actor_label(): actor for actor in actors}
        assert len(labels) == len(actors), "Duplicate actor labels in the Gathering shell"
        if "Generated Gathering holding floor" in labels:
            return world
        encounter = self.only_actor(ue.GirlSaviorCombatEncounter)
        recast = self.only_actor(ue.RecastNavMesh)
        cache_groups = {}
        exit_groups = {}
        kept = {labels[label] for label in SHELL_LABELS}
        kept.update([route, encounter, recast, self.only_actor(ue.GirlSaviorCombatFeedbackPresenter)])
        for key in ("Early", "Shared", "Final"):
            cache = next(cache for cache in route.loot_caches if str(cache.cache_id) == f"ResourceGathering.Cache.{key}")
            symbols = [labels[f"{key} Cache Symbol {index}"] for index in range(1, 3 if key == "Shared" else 2)]
            cache_groups[key] = (cache, symbols)
            kept.update([cache, *symbols])
        for key, point in (("Early", route.early_extraction), ("Final", route.final_extraction)):
            symbols = [labels[f"SupplyVault_{key}Exit{suffix}"] for suffix in ("Mark", "Light")]
            exit_groups[key] = (point, symbols)
            kept.update([point, *symbols])
        branch_signs = {key: labels[f"{key} Branch Sign"] for key in ("Quiet", "Risk")}
        kept.update(branch_signs.values())
        set_props(encounter, rooms=[], placed_enemies=[], placed_targets=[], waves_enabled=False)
        set_props(route, fixed_resource_gathering_route=ue.GirlSaviorFixedResourceGatheringRouteBindings())
        for actor in sorted(labels.values(), key=lambda item: item.get_attach_parent_actor() is None):
            if actor not in kept and not isinstance(actor, (ue.WorldSettings, ue.LevelScriptActor)):
                assert self.actors.destroy_actor(actor), actor.get_actor_label()

        holding = v(*HOLDING_CENTER)
        self.move_group(labels[SAFE_LABELS[0]], [labels[label] for label in SAFE_LABELS[1:]], holding + v(-805, 0, 100))
        self.spawn_box("floor", holding + v(0, 0, -20), (2400, 2400, 40))
        for x, y in ((1, 0), (0, 1), (-1, 0), (0, -1)):
            self.spawn_box(f"wall {x} {y}", holding + v(x * 1180, y * 1180, 175),
                           (40, 2400, 350) if x else (2400, 40, 350))
        camera = self.spawn(ue.GirlSaviorCameraRoomBounds, "Generated Gathering holding camera", holding)
        camera.membership_box.set_box_extent(v(1199, 1199, 360), False)

        nav = labels["SupplyVault_NavBounds"]
        _, bounds = nav.get_actor_bounds(False)
        scale = nav.get_actor_scale3d()
        assert min(bounds.x, bounds.y, bounds.z) > 0
        nav.set_actor_scale3d(v(scale.x * 16400 / bounds.x, scale.y * 4000 / bounds.y, scale.z * 420 / bounds.z))
        self.move(nav, v(0, 0, 40))
        set_props(recast, runtime_generation=ue.RuntimeGenerationType.DYNAMIC)

        for index, (key, (cache, symbols)) in enumerate(cache_groups.items()):
            self.move_group(cache, symbols, v(-285, -375, -8000 - index * 2000))
            for actor in symbols:
                self.add_tag(actor, f"GeneratedGathering.Cue.Cache.{key}")
        for index, (key, (point, companions)) in enumerate(exit_groups.items()):
            self.move_group(point, companions, v(270, 320, -3910 - index * 2000))
            for actor in companions:
                self.add_tag(actor, f"GeneratedGathering.Exit.{key}")
        for key, offset in (("Quiet", v(0, 680, 6)), ("Risk", v(680, 0, 6))):
            actor = branch_signs[key]
            self.move(actor, v(0, 0, CUE_STAGING_Z) + offset)
            self.add_tag(actor, "GeneratedGathering.Cue.Fork")
            self.add_tag(actor, f"GeneratedGathering.Cue.{key}")
        encounter.first_room_volume.set_relative_location(v(0, 0, -16000), False, False)
        encounter.exit_volume.set_relative_location(v(0, 0, -16000), False, False)
        assert self.levels.save_current_level(), self.shell_map
        return world

    def catalog_records(self):
        ue = self.ue
        templates = []
        for name in TEMPLATES:
            module_class = self.assets.load_blueprint_class(f"{MODULE_ROOT}/BP_RescueRoom{name}")
            assert module_class, name
            defaults = ue.get_default_object(module_class)
            assert str(defaults.template_id) == template_id(name)
            assert (defaults.footprint_in_grid_steps.x, defaults.footprint_in_grid_steps.y) == (GRID_CELLS, GRID_CELLS)
            assert list(defaults.allowed_yaw_quarter_turns) == [0, 1, 2, 3]
            templates.append(ue.GirlSaviorExpeditionAssemblyTemplate(
                template_id=template_id(name), region_id=self.region_id, module_class=module_class,
                footprint_in_grid_steps=defaults.footprint_in_grid_steps, openings=defaults.openings,
                allowed_yaw_quarter_turns=defaults.allowed_yaw_quarter_turns,
                allowed_active_opening_sets=defaults.allowed_active_opening_sets))

        shapes, role_templates = [], set()
        for (length, direction), (cells, paths, edges, room_templates) in self.shapes.items():
            slots = []
            for name, (x, y) in cells.items():
                role = slot_role(name)
                template = room_templates[name]
                role_templates.add((role, template))
                objective = {"EarlyHub": EARLY_CACHE, "SharedCache": SHARED_CACHE}.get(name)
                slots.append(ue.GirlSaviorExpeditionAssemblySlot(
                    slot_id=room_id(name), role_id=role, grid_center=ue.IntPoint(x * GRID_CELLS, y * GRID_CELLS),
                    maximum_footprint=ue.IntPoint(GRID_CELLS, GRID_CELLS), required_variant_id=variant_id(role, template),
                    risk_branch=name.startswith("Risk"), late_stage=name == "Risk2",
                    **({"objective_id": objective} if objective else {})))
            links = []
            for first, second in edges:
                gated = (first, second) == ("SharedCache", "Final")
                connection = "Gate.Final" if gated else f"Join.{first}.{second}"
                links.append(ue.GirlSaviorExpeditionAssemblyLink(
                    connection_id=f"ResourceGathering.Generated.{connection}", first_slot_id=room_id(first),
                    second_slot_id=room_id(second), insert_kind=(ue.GirlSaviorRoomInsert.GATE if gated else ue.GirlSaviorRoomInsert.ARCH)))
            shapes.append(ue.GirlSaviorExpeditionAssemblyShape(
                shape_id=shape_name(length, direction), path_length=length, slots=slots, links=links,
                primary_path=[room_id(name) for name in paths[0]], alternate_path=[room_id(name) for name in paths[1]]))

        variants = []
        for role, template in sorted(role_templates):
            ordinary = role in ("Approach", "Risk")
            wave = self.load_asset(f"{WAVE_ROOT}/DA_WaveProfile_Pursuer") if ordinary else None
            variants.append(ue.GirlSaviorExpeditionAssemblyVariant(
                variant_id=variant_id(role, template), family_id=f"ResourceGathering.Family.{role}",
                type=(ue.GirlSaviorExpeditionRoomContentType.ORDINARY if ordinary else ue.GirlSaviorExpeditionRoomContentType.QUIET),
                wave_mode=(ue.GirlSaviorExpeditionWaveMode.ORDINARY if ordinary else ue.GirlSaviorExpeditionWaveMode.AUTHORED),
                tier=1, template_ids=[template_id(template)], allowed_slot_roles=[role], wave_profile=wave,
                pursuing_threat_ids=["Pursuer"] if ordinary else [], usable_approaches=2 if ordinary else 0,
                minimum_usable_approaches=1 if ordinary else 0, room_capacity=8 if ordinary else 0,
                approach_capacity=4 if ordinary else 0))
        return templates, shapes, variants

    def author(self, definition):
        ue = self.ue
        shell = self.create_shell()
        encounter = self.only_actor(ue.GirlSaviorCombatEncounter)
        encounter.modify()
        set_props(encounter, wave_settings=self.load_asset(f"{WAVE_ROOT}/DA_CombatWaveSettings"))
        if self.assets.does_asset_exist(self.catalog_path):
            catalog = self.load_asset(self.catalog_path)
        else:
            factory = ue.DataAssetFactory()
            set_props(factory, data_asset_class=ue.GirlSaviorExpeditionAssemblyCatalog.static_class())
            catalog = ue.AssetToolsHelpers.get_asset_tools().create_asset(self.catalog_name, DATA_ROOT, ue.DataAsset, factory)
        assert isinstance(catalog, ue.GirlSaviorExpeditionAssemblyCatalog), self.catalog_path
        templates, shapes, variants = self.catalog_records()
        catalog.modify()
        set_props(catalog, mission_id=self.mission_id, objective_id=OBJECTIVE, region_id=self.region_id, revision=1,
                  profile=ue.GirlSaviorExpeditionSelectionProfile.RESOURCE_GATHERING,
                  standard=self.load_asset(f"{DATA_ROOT}/DA_ExpeditionRoomConnectionStandard"), destination_map=shell,
                  fallback_definition=definition, templates=templates, shapes=shapes, variants=variants)
        errors = list(catalog.get_assembly_validation_errors())
        assert not errors, errors
        assert self.assets.save_loaded_asset(catalog, False), self.catalog_path
        set_props(self.only_actor(ue.GirlSaviorExpeditionRoute), generated_assembly_catalog=catalog)
        assert self.levels.save_current_level(), self.shell_map
        self.load_level("/Game/Maps/Demo")

    def verify(self, definition):
        ue = self.ue
        catalog = self.load_asset(self.catalog_path)
        errors = list(catalog.get_assembly_validation_errors())
        assert not errors, errors
        assert (str(catalog.mission_id), str(catalog.objective_id), str(catalog.region_id), catalog.revision) == (
            self.mission_id, OBJECTIVE, self.region_id, 1)
        assert catalog.profile == ue.GirlSaviorExpeditionSelectionProfile.RESOURCE_GATHERING
        assert catalog.fallback_definition == definition
        type_profile = self.load_asset(f"{DATA_ROOT}/TypeProfiles/DA_ExpeditionType_ResourceGathering")
        tuning = type_profile.settings.tuning
        assert tuning.type == catalog.profile and tuning.base_path_half_rooms == 18
        assert (tuning.minimum_path_length, tuning.maximum_path_length) == (9, 12)
        saved_shapes = {str(shape.shape_id): shape for shape in catalog.shapes}
        assert len(catalog.shapes) == len(saved_shapes) == len(self.shapes)
        for (length, direction), (cells, paths, edges, _) in self.shapes.items():
            shape = saved_shapes[shape_name(length, direction)]
            assert shape.path_length == length
            assert [list(map(str, path)) for path in (shape.primary_path, shape.alternate_path)] == [
                list(map(room_id, path)) for path in paths]
            assert {str(slot.slot_id): (slot.grid_center.x, slot.grid_center.y) for slot in shape.slots} == {
                room_id(name): (x * GRID_CELLS, y * GRID_CELLS) for name, (x, y) in cells.items()}
            assert [(str(link.first_slot_id), str(link.second_slot_id)) for link in shape.links] == [
                (room_id(first), room_id(second)) for first, second in edges]
            slots = {str(slot.slot_id): slot for slot in shape.slots}
            assert str(slots[room_id("EarlyHub")].objective_id) == EARLY_CACHE
            assert str(slots[room_id("SharedCache")].objective_id) == SHARED_CACHE
            assert {str(slot.objective_id) for slot in shape.slots if str(slot.objective_id) != "None"} == {EARLY_CACHE, SHARED_CACHE}
            gates = [link for link in shape.links if link.insert_kind == ue.GirlSaviorRoomInsert.GATE]
            assert len(gates) == 1 and str(gates[0].first_slot_id) == room_id("SharedCache")
            assert str(gates[0].second_slot_id) == room_id("Final")
        shell = self.load_level(self.shell_map)
        assert catalog.destination_map == shell
        route = self.only_actor(ue.GirlSaviorExpeditionRoute)
        encounter = self.only_actor(ue.GirlSaviorCombatEncounter)
        assert str(route.mission_id) == self.mission_id and route.get_editor_property("generated_assembly_catalog") == catalog
        self.check_local_payload(shell, route)
        assert all(not encounter.get_editor_property(name) for name in ("rooms", "placed_enemies", "placed_targets", "waves_enabled"))
        assert encounter.get_editor_property("wave_settings") == self.load_asset(f"{WAVE_ROOT}/DA_CombatWaveSettings")
        assert route.get_editor_property("fixed_resource_gathering_route").get_editor_property("layout") is None
        assert not any(isinstance(actor, ue.GirlSaviorExpeditionRoomModule) for actor in self.actors.get_all_level_actors())
        assert str(route.early_extraction.source_id) == "ResourceGathering.Exit.Early"
        assert str(route.final_extraction.source_id) == "ResourceGathering.Exit.Final"
        caches = {str(cache.cache_id): cache for cache in route.loot_caches}
        assert len(caches) == len(route.loot_caches) == 3
        shell_actors = self.actors.get_all_level_actors()
        for key in ("Early", "Shared", "Final"):
            cache = caches[f"ResourceGathering.Cache.{key}"]
            assert str(cache.source_id) == str(cache.cache_id)
            assert cache.cache_definition.get_name() == f"DA_LootCache_ResourceGathering{key}"
            assert cache.get_editor_property("requires_objective") == (key == "Final")
            assert sum(actor.actor_has_tag(f"GeneratedGathering.Cue.Cache.{key}") for actor in shell_actors) == (2 if key == "Shared" else 1)
        assert sum(actor.actor_has_tag("GeneratedGathering.Cue.Fork") for actor in shell_actors) == 2
        for key in ("Early", "Final"):
            assert sum(actor.actor_has_tag(f"GeneratedGathering.Exit.{key}") for actor in shell_actors) == 2
        return catalog, sorted(saved_shapes)

    @staticmethod
    def check_local_payload(world, route):
        local_prefix = world.get_path_name() + ":"
        payload = [route.early_extraction, route.final_extraction, *route.loot_caches]
        assert all(actor and actor.get_path_name().startswith(local_prefix) for actor in payload), local_prefix

    def verify_fallback(self, definition):
        assert str(definition.mission_id) == self.mission_id
        assert definition.destination_map.get_path_name() == self.map_object_path(self.source_map)
        # Older starting-region cards let the catalog supply Abyss.Start.
        allowed_regions = ("None", self.region_id) if self.region_name == "Starting" else (self.region_id,)
        assert str(definition.region_id) in allowed_regions
        gathering = definition.get_editor_property("resource_gathering")
        assert (str(gathering.objective_id), str(gathering.early_target_cache_id),
                str(gathering.shared_target_cache_id)) == (OBJECTIVE, EARLY_CACHE, SHARED_CACHE)
        fallback = self.load_level(self.source_map)
        route = self.only_actor(self.ue.GirlSaviorExpeditionRoute)
        assert str(route.mission_id) == self.mission_id
        assert route.get_editor_property("fixed_resource_gathering_route").get_editor_property("layout")
        self.check_local_payload(fallback, route)

    def run(self, mode):
        ue = self.ue
        assert mode in ("Author", "Verify", "Activate"), mode
        assert not self.levels.is_in_play_in_editor()
        assert not ue.EditorLoadingAndSavingUtils.get_dirty_map_packages()
        definitions = {name: self.load_asset(f"{DATA_ROOT}/DA_Expedition_{map_name}")
                       for name, (map_name, _, _) in REGIONS.items()}
        definition = definitions[self.region_name]
        self.verify_fallback(definition)
        if mode == "Author":
            policy = definition.launch_policy
            assert policy.policy == ue.GirlSaviorExpeditionLaunchPolicy.AUTHORED or (
                policy.policy == ue.GirlSaviorExpeditionLaunchPolicy.GENERATED
                and policy.assembly_catalog == self.load_asset(self.catalog_path))
            self.author(definition)
        catalog, shapes = self.verify(definition)
        if mode == "Activate":
            policy = definition.launch_policy
            set_props(policy, policy=ue.GirlSaviorExpeditionLaunchPolicy.GENERATED, assembly_catalog=catalog,
                      teaching_room_ids=[])
            definition.modify()
            set_props(definition, launch_policy=policy)
            assert self.assets.save_loaded_asset(definition, False), self.definition_path
        policy = definition.launch_policy
        if policy.policy == ue.GirlSaviorExpeditionLaunchPolicy.GENERATED:
            assert policy.assembly_catalog == catalog and not policy.teaching_room_ids
        else:
            assert policy.policy == ue.GirlSaviorExpeditionLaunchPolicy.AUTHORED and mode != "Activate"
        if expected := os.environ.get("GS_STEP29_EXPECT_POLICY"):
            assert expected in ("Authored", "Generated"), expected
            assert policy.policy == getattr(ue.GirlSaviorExpeditionLaunchPolicy, expected.upper())
        result = {"mode": mode, "region": self.region_name, "catalog": catalog.get_path_name(),
                  "shell": self.shell_map, "fallback": self.source_map, "shapes": shapes,
                  "starting_policy": str(definitions["Starting"].launch_policy.policy),
                  "borderland_policy": str(definitions["Borderland"].launch_policy.policy)}
        if output := os.environ.get("GS_STEP29_RESULT"):
            path = Path(output)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(json.dumps(result, indent=2), encoding="utf-8")
        ue.log(f"GIRLSAVIOR_STEP29_GATHERING_{mode.upper()}_PASS {json.dumps(result)}")


if __name__ == "__main__":
    authoring = GatheringAuthoring(os.environ.get("GS_STEP29_REGION", "Starting"))
    try:
        authoring.run(os.environ.get("GS_STEP29_MODE", "Verify"))
    finally:
        if os.environ.get("GS_STEP29_QUIT_EDITOR") == "1":
            authoring.ue.SystemLibrary.quit_editor()
