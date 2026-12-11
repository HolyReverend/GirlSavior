"""Author, reread, or activate the Step 31 Stonebreaker Hunt in Unreal Editor."""

import json
import os
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from AuthorGeneratedResourceGathering29 import (
    DATA_ROOT, GRID_CELLS, HOLDING_CENTER, MODULE_ROOT, WAVE_ROOT, GatheringAuthoring,
    set_props, template_for, template_id,
)
from AuthorGeneratedWeaponSearches30 import WeaponAuthoring


MISSION = "Hunt.Stonebreaker"
TARGET = f"{MISSION}.Target"
ARENA_LABELS = ("Arena Cover Column", "Marked Arena Threshold", "Marked Stonebreaker Origin")
WARD_LABELS = ("CP1_SafeNavExclusion", "CP3_SafeProjectilePanel", "Spawn Pocket South Wall",
               "Spawn Pocket North Wall", "Spawn Pocket Threshold")
WARD_ORIGIN = "CP1_SafePocket"
WARD_ACTORS = (WARD_ORIGIN, "CP1_PlayerStart", *WARD_LABELS)
CACHE_REQUIREMENTS = {f"{MISSION}.SupplyCache": False, f"{MISSION}.FinalCache": True}


def geometry(length, turn_early):
    path = ["Start", "HuntApproach", "EarlyExit", *(f"Passage{i}" for i in range(1, length - 5)),
            "QuietApproach", "HuntTarget", "FinalExit"]
    # Both approaches leave the ward toward +X. The final two links run along
    # +Y so the exact authored arena payload fits either route.
    turn_index = 2 if turn_early else length - 4
    cells = {room: (min(index, turn_index), max(0, index - turn_index)) for index, room in enumerate(path)}
    edges = list(zip(path, path[1:]))
    openings = {name: set() for name in path}
    for first, second in edges:
        ax, ay = cells[first]
        bx, by = cells[second]
        dx, dy = bx - ax, by - ay
        assert abs(dx) + abs(dy) == 1, (first, second)
        openings[first].add((dx, dy))
        openings[second].add((-dx, -dy))
    assert len(path) == len(set(cells.values())) == length
    assert openings["HuntTarget"] == {(0, -1), (0, 1)}
    return cells, path, edges, {name: template_for(sides) for name, sides in openings.items()}


def slot_id(name):
    return f"{MISSION}.Generated.{name}"


def shape_id(length, turn_early):
    return slot_id(f"Path{length}.{'Turn' if turn_early else 'Straight'}")


def variant_id(role, template, wave):
    return slot_id(f"Variant.{role}.{template}.{wave or 'Fixed'}")


class HuntAuthoring(GatheringAuthoring):
    def __init__(self):
        super().__init__("Starting")
        self.mission_id = MISSION
        self.catalog_name = "DA_ExpeditionAssembly_HuntStonebreaker"
        self.catalog_path = f"{DATA_ROOT}/{self.catalog_name}"
        self.definition_path = f"{DATA_ROOT}/DA_Expedition_HuntStonebreaker"
        self.source_map = "/Game/Maps/TestMaps/HuntStonebreaker"
        self.shell_map = f"{self.source_map}Generated"
        tuning = self.load_asset(f"{DATA_ROOT}/TypeProfiles/DA_ExpeditionType_Hunt").settings.tuning
        assert tuning.type == self.ue.GirlSaviorExpeditionSelectionProfile.HUNT
        self.shapes = {(length, turn): geometry(length, turn)
                       for length in range(tuning.minimum_path_length, tuning.maximum_path_length + 1)
                       for turn in (False, True)}

    def payload(self, world, route):
        caches = {str(cache.cache_id): cache for cache in route.loot_caches}
        assert set(caches) == set(CACHE_REQUIREMENTS) and len(route.loot_caches) == len(caches), caches.keys()
        for key, gated in CACHE_REQUIREMENTS.items():
            cache = caches[key]
            assert str(cache.source_id) in ("None", key)
            assert cache.get_editor_property("requires_objective") == gated and cache.cache_definition
        target = route.marked_hunt_target
        assert target and target.actor_has_tag(TARGET) and target.definition.role == self.ue.GirlSaviorEnemyRole.STONEBREAKER
        assert route.get_editor_property("upgrade_catalog")
        assert not route.campfire and not route.rescue_portal and not route.weapon_pickup
        assert str(route.early_extraction.source_id) == f"{MISSION}.EarlyExtraction"
        assert str(route.final_extraction.source_id) == f"{MISSION}.FinalExtraction"
        actors = [target, route.early_extraction, route.final_extraction, *caches.values()]
        self.check_local_payload(world, route)
        assert all(actor.get_path_name().startswith(world.get_path_name() + ":") for actor in actors)
        return actors

    def create_shell(self):
        ue, v = self.ue, self.vector
        if self.assets.does_asset_exist(self.shell_map):
            world = self.load_level(self.shell_map)
        else:
            assert self.levels.new_level_from_template(self.shell_map, self.source_map), self.shell_map
            world = self.editor.get_editor_world()
        assert world.get_path_name() == self.map_object_path(self.shell_map)
        route = self.only_actor(ue.GirlSaviorExpeditionRoute)
        payload = self.payload(world, route)
        actors = self.actors.get_all_level_actors()
        labels = {actor.get_actor_label(): actor for actor in actors}
        holding = v(*HOLDING_CENTER)
        ward_center = holding + v(-805, 0, 100)
        # The Hunt pocket already opens along +X, even though its authored route turns toward +Y.
        for name, (offset, rotation) in self.ward_payload.items():
            actor = labels[name]
            actor.modify()
            actor.set_actor_rotation(rotation, False)
            self.move(actor, ward_center + offset)
        if "Generated Hunt holding floor" in labels:
            return world

        encounter = self.only_actor(ue.GirlSaviorCombatEncounter)
        target = route.marked_hunt_target
        ward = encounter.get_editor_property("safe_area")
        player_start = labels["CP1_PlayerStart"]
        nav = labels["CP1_NavBounds"]
        recast = self.only_actor(ue.RecastNavMesh)
        ward_companions = [labels[label] for label in WARD_LABELS]
        arena_companions = [labels[label] for label in ARENA_LABELS]
        point_groups = [(route.early_extraction, [labels["Early Extraction Light"]], "Early"),
                        (route.final_extraction, [labels["Final Extraction Light"]], "Final")]
        kept = {route, encounter, ward, player_start, nav, recast, *payload, *ward_companions, *arena_companions,
                self.only_actor(ue.GirlSaviorCombatFeedbackPresenter)}
        kept.update(labels[name] for name in ("CP1_Directional", "CP1_SkyFill", "CP4_FixedExposure"))
        kept.update(actor for _, companions, _ in point_groups for actor in companions)
        set_props(encounter, rooms=[], placed_targets=[], placed_enemies=[target], waves_enabled=False)
        set_props(route, checkpoint_landmarks={})
        set_props(target, fixture_room_bounds=None)
        for actor in sorted(actors, key=lambda actor: actor.get_attach_parent_actor() is None):
            if actor not in kept and not isinstance(actor, (ue.WorldSettings, ue.LevelScriptActor)):
                assert self.actors.destroy_actor(actor), actor.get_actor_label()

        arena_shift = v(0, -7200, -10000)
        for actor in (target, *arena_companions):
            self.move(actor, actor.get_actor_location() + arena_shift)
        for actor in arena_companions:
            self.add_tag(actor, "GeneratedHunt.ArenaCompanion")

        for actor in ward_companions:
            self.add_tag(actor, "GeneratedHunt.WardCompanion")
        self.spawn_box("floor", holding + v(0, 0, -20), (2400, 2400, 40))
        for x, y in ((1, 0), (0, 1), (-1, 0), (0, -1)):
            self.spawn_box(f"wall {x} {y}", holding + v(x * 1180, y * 1180, 175),
                           (40, 2400, 350) if x else (2400, 40, 350))
        camera = self.spawn(ue.GirlSaviorCameraRoomBounds, "Generated Hunt holding camera", holding)
        camera.membership_box.set_box_extent(v(1199, 1199, 360), False)
        _, bounds = nav.get_actor_bounds(False)
        scale = nav.get_actor_scale3d()
        assert min(bounds.x, bounds.y, bounds.z) > 0
        # Include the holding room and both route geometries through the maximum length.
        nav.set_actor_scale3d(v(scale.x * 22000 / bounds.x, scale.y * 13500 / bounds.y, scale.z * 420 / bounds.z))
        self.move(nav, v(1000, 9500, 40))
        set_props(recast, runtime_generation=ue.RuntimeGenerationType.DYNAMIC)

        for index, (point, companions, tag) in enumerate(point_groups):
            self.move_group(point, companions, v(270, 320, -3910 - index * 1000))
            for actor in companions:
                self.add_tag(actor, f"GeneratedHunt.{tag}Companion")
        for index, cache in enumerate(route.loot_caches):
            set_props(cache, source_id=cache.cache_id)
            self.move(cache, v(-285, -375, -6800 - index * 600))
        encounter.first_room_volume.set_relative_location(v(0, 0, -16000), False, False)
        encounter.exit_volume.set_relative_location(v(0, 0, -16000), False, False)
        assert self.levels.save_current_level(), self.shell_map
        return world

    def spawn_box(self, label, center, dimensions):
        ue = self.ue
        actor = self.spawn(ue.StaticMeshActor, f"Generated Hunt holding {label}", center)
        mesh = actor.static_mesh_component
        assert mesh.set_static_mesh(self.load_asset("/Engine/BasicShapes/Cube")), label
        actor.set_actor_scale3d(self.vector(*(size / 100 for size in dimensions)))
        mesh.set_collision_profile_name("BlockAll")
        mesh.set_collision_response_to_channel(ue.CollisionChannel.ECC_CAMERA_OCCLUSION, ue.CollisionResponseType.ECR_IGNORE)

    def catalog_records(self):
        ue = self.ue
        templates = []
        for name in ("End", "Straight", "Turn"):
            module_class = self.assets.load_blueprint_class(f"{MODULE_ROOT}/BP_RescueRoom{name}")
            assert module_class, name
            defaults = ue.get_default_object(module_class)
            assert str(defaults.template_id) == template_id(name)
            assert (defaults.footprint_in_grid_steps.x, defaults.footprint_in_grid_steps.y) == (GRID_CELLS, GRID_CELLS)
            templates.append(ue.GirlSaviorExpeditionAssemblyTemplate(
                template_id=template_id(name), region_id=self.region_id, module_class=module_class,
                footprint_in_grid_steps=defaults.footprint_in_grid_steps, openings=defaults.openings,
                allowed_yaw_quarter_turns=defaults.allowed_yaw_quarter_turns,
                allowed_active_opening_sets=defaults.allowed_active_opening_sets))

        shapes, variant_specs = [], set()
        for (length, turn), (cells, path, edges, room_templates) in self.shapes.items():
            slots = []
            for name in path:
                x, y = cells[name]
                role = "Passage" if name.startswith("Passage") else name
                template = room_templates[name]
                wave = "Pursuer" if role == "HuntApproach" else None
                if name == "Passage1":
                    wave = "Shooter" if turn else "Pursuer"
                variant_specs.add((role, template, wave or ""))
                target = role == "HuntTarget"
                slots.append(ue.GirlSaviorExpeditionAssemblySlot(
                    slot_id=slot_id(name), role_id=role, grid_center=ue.IntPoint(x * GRID_CELLS, y * GRID_CELLS),
                    maximum_footprint=ue.IntPoint(GRID_CELLS, GRID_CELLS), required_variant_id=variant_id(role, template, wave),
                    **({"objective_id": TARGET} if target else {})))
            links = []
            for first, second in edges:
                gated = (first, second) == ("HuntTarget", "FinalExit")
                links.append(ue.GirlSaviorExpeditionAssemblyLink(
                    connection_id=slot_id("Gate.Final" if gated else f"Join.{first}.{second}"),
                    first_slot_id=slot_id(first), second_slot_id=slot_id(second),
                    insert_kind=ue.GirlSaviorRoomInsert.GATE if gated else ue.GirlSaviorRoomInsert.ARCH))
            shapes.append(ue.GirlSaviorExpeditionAssemblyShape(
                shape_id=shape_id(length, turn), path_length=length, slots=slots, links=links,
                primary_path=[slot_id(name) for name in path]))

        variants = []
        room_type = ue.GirlSaviorExpeditionRoomContentType
        mode = ue.GirlSaviorExpeditionWaveMode
        for role, template, wave in sorted(variant_specs):
            target = role == "HuntTarget"
            content_type = room_type.ORDINARY if wave else (room_type.ELITE if target else room_type.QUIET)
            variants.append(ue.GirlSaviorExpeditionAssemblyVariant(
                variant_id=variant_id(role, template, wave), family_id=slot_id(f"Family.{role}.{wave or 'Fixed'}"),
                type=content_type, wave_mode=mode.ORDINARY if wave else mode.AUTHORED, mission_target=target,
                tier=1, template_ids=[template_id(template)], allowed_slot_roles=[role],
                wave_profile=self.load_asset(f"{WAVE_ROOT}/DA_WaveProfile_{wave}") if wave else None,
                pursuing_threat_ids=[wave] if wave else [], usable_approaches=2 if wave else 0,
                minimum_usable_approaches=1 if wave else 0, room_capacity=8 if wave else 0,
                approach_capacity=4 if wave else 0))
        return templates, shapes, variants

    def author(self, definition):
        ue = self.ue
        shell = self.create_shell()
        encounter = self.only_actor(ue.GirlSaviorCombatEncounter)
        enemy_classes = {getattr(ue.GirlSaviorEnemyRole, name.upper()):
                         self.assets.load_blueprint_class(f"/Game/Blueprints/Combat/BP_Enemy{name}")
                         for name in ("Pursuer", "Shooter", "Charger")}
        assert all(enemy_classes.values()), enemy_classes
        encounter.modify()
        set_props(encounter, wave_settings=self.load_asset(f"{WAVE_ROOT}/DA_CombatWaveSettings"), enemy_classes=enemy_classes)
        if self.assets.does_asset_exist(self.catalog_path):
            catalog = self.load_asset(self.catalog_path)
        else:
            factory = ue.DataAssetFactory()
            set_props(factory, data_asset_class=ue.GirlSaviorExpeditionAssemblyCatalog.static_class())
            catalog = ue.AssetToolsHelpers.get_asset_tools().create_asset(self.catalog_name, DATA_ROOT, ue.DataAsset, factory)
        assert isinstance(catalog, ue.GirlSaviorExpeditionAssemblyCatalog), self.catalog_path
        templates, shapes, variants = self.catalog_records()
        catalog.modify()
        set_props(catalog, mission_id=MISSION, objective_id=TARGET, region_id=self.region_id, revision=1,
                  profile=ue.GirlSaviorExpeditionSelectionProfile.HUNT,
                  standard=self.load_asset(f"{DATA_ROOT}/DA_ExpeditionRoomConnectionStandard"),
                  destination_map=shell, fallback_definition=definition, templates=templates, shapes=shapes, variants=variants)
        errors = list(catalog.get_assembly_validation_errors())
        assert not errors, errors
        assert self.assets.save_loaded_asset(catalog, False), self.catalog_path
        set_props(self.only_actor(ue.GirlSaviorExpeditionRoute), generated_assembly_catalog=catalog)
        assert self.levels.save_current_level(), self.shell_map
        self.load_level("/Game/Maps/Demo")

    def verify_fallback(self, definition):
        assert str(definition.mission_id) == MISSION and str(definition.hunt.target_instance_id) == TARGET
        assert definition.destination_map.get_path_name() == self.map_object_path(self.source_map)
        self.region_id = str(definition.region_id)
        if self.region_id == "None":
            self.region_id = "Abyss.Start"
        world = self.load_level(self.source_map)
        route = self.only_actor(self.ue.GirlSaviorExpeditionRoute)
        assert str(route.mission_id) == MISSION and route.marked_hunt_target.fixture_room_bounds
        labels = {actor.get_actor_label(): actor for actor in self.actors.get_all_level_actors()}
        center = self.vector(0, 7200, 0)
        self.arena_payload = {
            name: (labels[name].get_actor_location() - center, labels[name].get_actor_rotation())
            for name in (*ARENA_LABELS, route.marked_hunt_target.get_actor_label())
        }
        ward_origin = labels[WARD_ORIGIN].get_actor_location()
        self.ward_payload = {
            name: (labels[name].get_actor_location() - ward_origin, labels[name].get_actor_rotation())
            for name in WARD_ACTORS
        }
        return WeaponAuthoring.payload_signature(self.payload(world, route))

    def verify(self, definition, fallback_payload):
        ue = self.ue
        catalog = self.load_asset(self.catalog_path)
        assert (str(catalog.mission_id), str(catalog.objective_id), str(catalog.region_id), catalog.revision) == (
            MISSION, TARGET, self.region_id, 1)
        assert catalog.profile == ue.GirlSaviorExpeditionSelectionProfile.HUNT and catalog.fallback_definition == definition
        errors = list(catalog.get_assembly_validation_errors())
        assert not errors, errors
        variants = {str(variant.variant_id): variant for variant in catalog.variants}
        targets = [variant for variant in variants.values() if variant.mission_target]
        assert len(targets) == 1 and targets[0].type == ue.GirlSaviorExpeditionRoomContentType.ELITE
        assert not targets[0].wave_profile and list(map(str, targets[0].allowed_slot_roles)) == ["HuntTarget"]
        saved_shapes = {str(shape.shape_id): shape for shape in catalog.shapes}
        assert len(catalog.shapes) == len(saved_shapes) == len(self.shapes)
        for (length, turn), (cells, path, edges, room_templates) in self.shapes.items():
            shape = saved_shapes[shape_id(length, turn)]
            assert shape.path_length == length and list(map(str, shape.primary_path)) == list(map(slot_id, path))
            assert not shape.alternate_path and str(shape.pocket_slot_id) == "None"
            assert {str(slot.slot_id): (slot.grid_center.x, slot.grid_center.y) for slot in shape.slots} == {
                slot_id(name): (x * GRID_CELLS, y * GRID_CELLS) for name, (x, y) in cells.items()}
            assert [(str(link.first_slot_id), str(link.second_slot_id)) for link in shape.links] == [
                (slot_id(first), slot_id(second)) for first, second in edges]
            objective = [slot for slot in shape.slots if str(slot.objective_id) != "None"]
            assert len(objective) == 1 and str(objective[0].objective_id) == TARGET
            assert str(objective[0].slot_id) == slot_id("HuntTarget") and objective[0].required_variant_id == targets[0].variant_id
            gates = [link for link in shape.links if link.insert_kind == ue.GirlSaviorRoomInsert.GATE]
            assert len(gates) == 1 and str(gates[0].first_slot_id) == slot_id("HuntTarget")
            assert str(gates[0].second_slot_id) == slot_id("FinalExit")
            for name, slot in zip(path, shape.slots):
                variant = variants[str(slot.required_variant_id)]
                assert list(map(str, variant.template_ids)) == [template_id(room_templates[name])]
                wave = ("Shooter" if turn else "Pursuer") if name == "Passage1" else (
                    "Pursuer" if name == "HuntApproach" else None)
                expected_wave = self.load_asset(f"{WAVE_ROOT}/DA_WaveProfile_{wave}") if wave else None
                assert variant.wave_profile == expected_wave, (name, variant.wave_profile, expected_wave)

        shell = self.load_level(self.shell_map)
        route = self.only_actor(ue.GirlSaviorExpeditionRoute)
        encounter = self.only_actor(ue.GirlSaviorCombatEncounter)
        assert catalog.destination_map == shell and str(route.mission_id) == MISSION
        assert route.get_editor_property("generated_assembly_catalog") == catalog
        assert WeaponAuthoring.payload_signature(self.payload(shell, route)) == fallback_payload
        assert all(str(cache.source_id) == str(cache.cache_id) for cache in route.loot_caches)
        assert list(encounter.get_editor_property("placed_enemies")) == [route.marked_hunt_target]
        assert not route.marked_hunt_target.fixture_room_bounds
        assert all(not encounter.get_editor_property(prop) for prop in ("rooms", "placed_targets", "waves_enabled"))
        assert encounter.get_editor_property("wave_settings") == self.load_asset(f"{WAVE_ROOT}/DA_CombatWaveSettings")
        assert len(encounter.get_editor_property("enemy_classes")) == 3
        recast = self.only_actor(ue.RecastNavMesh)
        assert recast.get_editor_property("runtime_generation") == ue.RuntimeGenerationType.DYNAMIC
        shell_actors = self.actors.get_all_level_actors()
        assert not any(isinstance(actor, (ue.GirlSaviorExpeditionRoomModule, ue.GirlSaviorCombatDoor)) for actor in shell_actors)
        labels = {actor.get_actor_label(): actor for actor in shell_actors}
        for group, expected in (("Ward", WARD_LABELS), ("Arena", ARENA_LABELS),
                                ("Early", ("Early Extraction Light",)), ("Final", ("Final Extraction Light",))):
            assert {actor.get_actor_label() for actor in shell_actors if actor.actor_has_tag(f"GeneratedHunt.{group}Companion")} == set(expected)
        for name, (offset, rotation) in self.arena_payload.items():
            assert (labels[name].get_actor_location() - self.vector(0, 0, -10000) - offset).length() < 0.1, name
            assert labels[name].get_actor_rotation() == rotation, name
        ward_origin = self.vector(*HOLDING_CENTER) + self.vector(-805, 0, 100)
        for name, (offset, rotation) in self.ward_payload.items():
            assert (labels[name].get_actor_location() - ward_origin - offset).length() < 0.1, name
            assert labels[name].get_actor_rotation() == rotation, name
        return catalog, sorted(saved_shapes)

    def run(self, mode):
        ue = self.ue
        policies = ue.GirlSaviorExpeditionLaunchPolicy
        assert mode in ("Author", "Verify", "Activate"), mode
        assert not self.levels.is_in_play_in_editor()
        assert not ue.EditorLoadingAndSavingUtils.get_dirty_map_packages()
        definition = self.load_asset(self.definition_path)
        fallback_payload = self.verify_fallback(definition)
        if mode == "Author":
            self.author(definition)
        catalog, shapes = self.verify(definition, fallback_payload)
        policy = definition.launch_policy
        if mode == "Activate" and policy.policy == policies.AUTHORED:
            set_props(policy, policy=policies.GENERATED, assembly_catalog=catalog, teaching_room_ids=[])
            definition.modify()
            set_props(definition, launch_policy=policy)
            assert self.assets.save_loaded_asset(definition, False), self.definition_path
        policy = definition.launch_policy
        assert policy.policy in (policies.AUTHORED, policies.GENERATED)
        if policy.policy == policies.GENERATED:
            assert policy.assembly_catalog == catalog and not policy.teaching_room_ids
        if expected := os.environ.get("GS_STEP31_EXPECT_POLICY"):
            assert expected in ("Authored", "Generated") and policy.policy == getattr(policies, expected.upper())
        assert definition.destination_map.get_path_name() == self.map_object_path(self.source_map)
        result = {"mode": mode, "mission": MISSION, "target": TARGET, "policy": str(policy.policy),
                  "catalog": catalog.get_path_name(), "shell": self.shell_map, "fallback": self.source_map, "shapes": shapes}
        if output := os.environ.get("GS_STEP31_RESULT"):
            report_path = Path(output)
            report_path.parent.mkdir(parents=True, exist_ok=True)
            report_path.write_text(json.dumps(result, indent=2), encoding="utf-8")
        ue.log(f"GIRLSAVIOR_STEP31_HUNT_{mode.upper()}_PASS {json.dumps(result)}")


if __name__ == "__main__":
    authoring = HuntAuthoring()
    try:
        authoring.run(os.environ.get("GS_STEP31_MODE", "Verify"))
    finally:
        if os.environ.get("GS_STEP31_QUIT_EDITOR") == "1":
            authoring.ue.SystemLibrary.quit_editor()
