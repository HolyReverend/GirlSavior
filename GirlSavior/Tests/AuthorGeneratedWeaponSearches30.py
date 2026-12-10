"""Author, reread, or activate one Step 30 weapon search in Unreal Editor."""

import json
import os
import sys
from pathlib import Path

# Reuse the saved-world handling and the shared 24 m module metadata from Step 29.
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from AuthorGeneratedResourceGathering29 import (
    DATA_ROOT, GRID_CELLS, HOLDING_CENTER, MODULE_ROOT, GatheringAuthoring, set_props, template_for, template_id,
)


CARDS = {
    "Shotgun": ("SupplyVault", "Supply.Entry", "Supply.Storage", "ShotgunPickup",
                "PURSUER", ("PURSUER", "PURSUER", "SHOOTER")),
    "AssaultRifle": ("AbandonedGuardroom", "Guard.Entry", "Guard.Hall", "AssaultRiflePickup",
                     "SHOOTER", ("PURSUER", "SHOOTER", "CHARGER")),
}
ROLES = {"Intro": "WeaponIntroduction"}


def geometry(length, has_corner):
    path = ["Start", "Intro", "EarlyExit", *(f"Passage{i}" for i in range(1, length - 5)),
            "RequiredEncounter", "WeaponFind", "FinalExit"]
    # The first join always points +X from the protected start. Beyond retreat,
    # one candidate continues straight while the other turns onto a second axis.
    cells = {name: ((index, 0) if index <= 2 or not has_corner else (2, index - 2))
             for index, name in enumerate(path)}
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
    return cells, path, edges, {name: template_for(sides) for name, sides in openings.items()}


class WeaponAuthoring(GatheringAuthoring):
    def __init__(self, card):
        assert card in CARDS, f"Unknown GS_STEP30_CARD: {card}"
        import unreal

        self.ue = unreal
        self.assets = unreal.EditorAssetLibrary
        self.actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        self.levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.vector = unreal.Vector
        self.reward = card
        self.map_name, self.intro_room, self.clear_room, pickup, self.intro_role, self.clear_roles = CARDS[card]
        self.mission_id = f"WeaponSearch.{card}"
        self.pickup_id = f"{self.map_name}.{pickup}"
        self.required_id = f"{self.map_name}.RequiredEncounter"
        self.catalog_name = f"DA_ExpeditionAssembly_{self.map_name}"
        self.catalog_path = f"{DATA_ROOT}/{self.catalog_name}"
        self.definition_path = f"{DATA_ROOT}/DA_Expedition_{self.map_name}"
        self.source_map = f"/Game/Maps/TestMaps/{self.map_name}"
        self.shell_map = f"{self.source_map}Generated"
        self.holding_label = "Generated Weapon holding floor"
        settings = self.load_asset(f"{DATA_ROOT}/TypeProfiles/DA_ExpeditionType_WeaponSearch").settings
        tuning = settings.tuning
        assert tuning.type == unreal.GirlSaviorExpeditionSelectionProfile.WEAPON_SEARCH
        self.shapes = {(length, corner): geometry(length, corner)
                       for length in range(tuning.minimum_path_length, tuning.maximum_path_length + 1)
                       for corner in (False, True)}

    def slot_id(self, name):
        return f"{self.map_name}.Generated.{name}"

    def shape_id(self, length, corner):
        return self.slot_id(f"Path{length}.{'Turn' if corner else 'Straight'}")

    def variant_id(self, role, template):
        return self.slot_id(f"Variant.{role}.{template}")

    def label(self, suffix):
        return f"{self.map_name}_{suffix}"

    def enemy_groups(self, encounter, staged):
        groups = {"Introduction": [], "Required": []}
        identifiers = set()
        for enemy in encounter.get_editor_property("placed_enemies"):
            tags = list(map(str, enemy.get_editor_property("tags")))
            checkpoint_tags = [tag for tag in tags if tag.startswith("CheckpointEnemy.")]
            assert len(checkpoint_tags) == 1 and checkpoint_tags[0] not in identifiers, enemy.get_actor_label()
            checkpoint = checkpoint_tags[0]
            identifiers.add(checkpoint)
            if checkpoint.startswith(f"CheckpointEnemy.{self.intro_room}."):
                group = "Introduction"
            else:
                assert checkpoint.startswith(f"CheckpointEnemy.{self.clear_room}."), checkpoint
                group = "Required"
            if staged:
                assert [tag for tag in tags if tag.startswith("GeneratedWeapon.")] == [f"GeneratedWeapon.{group}"]
            groups[group].append(enemy)
        for group, roles in (("Introduction", (self.intro_role,)), ("Required", self.clear_roles)):
            expected = sorted(str(getattr(self.ue.GirlSaviorEnemyRole, role)) for role in roles)
            actual = sorted(str(enemy.get_editor_property("definition").role) for enemy in groups[group])
            assert actual == expected, (self.map_name, group, actual)
        return groups

    def payload(self, world, route):
        caches = {str(cache.cache_id): cache for cache in route.loot_caches}
        expected = {f"{self.map_name}.FinalCache"}
        if self.reward == "Shotgun":
            expected.add("SupplyVault.TrainingCache")
            training = caches["SupplyVault.TrainingCache"]
            awards = [(str(award.material_id), award.count) for award in training.cache_definition.fixed_awards]
            assert awards == [("PracticeStone", 3)] and not training.cache_definition.random_material_pool, awards
        assert set(caches) == expected and len(route.loot_caches) == len(caches), caches.keys()
        for cache_id, cache in caches.items():
            assert str(cache.source_id) in ("None", cache_id) and cache.cache_definition
            assert cache.get_editor_property("requires_objective")
        assert str(route.weapon_pickup.source_id) == self.pickup_id
        points = [route.weapon_pickup, route.early_extraction, route.final_extraction]
        named_sources = [str(point.source_id) for point in points if str(point.source_id) != "None"]
        assert len(set(named_sources)) == len(named_sources)
        actors = [*points, *caches.values()]
        if self.reward == "Shotgun":
            assert route.campfire and route.campfire.boundary and route.campfire.egress_anchors
            actors.extend([route.campfire, route.campfire.boundary, *route.campfire.egress_anchors])
        else:
            assert not route.campfire
        prefix = world.get_path_name() + ":"
        assert all(actor.get_path_name().startswith(prefix) for actor in actors), prefix
        return actors

    def stage_ward(self, ward, companions, player_start, destination):
        # The fixed blockout runs along +Y. Rotate the whole group to face the
        # first seam of the generated holding room and generated layout (+X).
        origin = ward.get_actor_location()
        for actor in (ward, *companions, player_start):
            offset = actor.get_actor_location() - origin
            rotation = actor.get_actor_rotation()
            rotation.yaw -= 90
            actor.set_actor_rotation(rotation, False)
            self.move(actor, destination + self.vector(offset.y, -offset.x, offset.z))

    def stage_point(self, point, companions, tag, destination):
        self.move_group(point, companions, destination)
        for actor in companions:
            self.add_tag(actor, f"GeneratedWeapon.{tag}Companion")

    def spawn_box(self, label, center, dimensions):
        actor = self.spawn(self.ue.StaticMeshActor, f"Generated Weapon holding {label}", center)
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
        payload = self.payload(world, route)
        actors = self.actors.get_all_level_actors()
        labels = {actor.get_actor_label(): actor for actor in actors}
        if self.holding_label in labels:
            return world

        encounter = self.only_actor(ue.GirlSaviorCombatEncounter)
        groups = self.enemy_groups(encounter, staged=False)
        ward = encounter.get_editor_property("safe_area")
        player_start = labels[self.label("PlayerStart")]
        ward_companions = [labels[self.label(suffix)] for suffix in ("SafeNavExclusion", "SafeProjectilePanel")]
        nav = labels[self.label("NavBounds")]
        recast = self.only_actor(ue.RecastNavMesh)
        point_groups = [
            (route.early_extraction, [labels[self.label("EarlyExit" + suffix)] for suffix in ("Mark", "Light")], "Early"),
            (route.final_extraction, [labels[self.label("FinalExit" + suffix)] for suffix in ("Mark", "Light")], "Final"),
            (route.weapon_pickup, [labels[self.label("WeaponStand")]], "Pickup"),
        ]
        kept = {route, encounter, ward, player_start, nav, recast, *ward_companions, *payload,
                *encounter.get_editor_property("placed_enemies"), self.only_actor(ue.GirlSaviorCombatFeedbackPresenter)}
        kept.update(labels[self.label(suffix)] for suffix in ("Directional", "SkyFill", "FixedExposure"))
        kept.update(actor for _, companions, _ in point_groups for actor in companions)
        set_props(encounter, rooms=[], placed_targets=[], waves_enabled=False, wave_settings=None)
        set_props(route, checkpoint_landmarks={})
        for group, enemies in groups.items():
            for index, enemy in enumerate(enemies):
                set_props(enemy, fixture_room_bounds=None)
                self.add_tag(enemy, f"GeneratedWeapon.{group}")
                self.move(enemy, v(index * 280, 0, -8500 if group == "Introduction" else -10000))
        for actor in sorted(actors, key=lambda item: item.get_attach_parent_actor() is None):
            if actor not in kept and not isinstance(actor, (ue.WorldSettings, ue.LevelScriptActor)):
                assert self.actors.destroy_actor(actor), actor.get_actor_label()

        holding = v(*HOLDING_CENTER)
        for actor in ward_companions:
            self.add_tag(actor, "GeneratedWeapon.WardCompanion")
        self.stage_ward(ward, ward_companions, player_start, holding + v(-805, 0, 100))
        self.spawn_box("floor", holding + v(0, 0, -20), (2400, 2400, 40))
        for x, y in ((1, 0), (0, 1), (-1, 0), (0, -1)):
            self.spawn_box(f"wall {x} {y}", holding + v(x * 1180, y * 1180, 175),
                           (40, 2400, 350) if x else (2400, 40, 350))
        camera = self.spawn(ue.GirlSaviorCameraRoomBounds, "Generated Weapon holding camera", holding)
        camera.membership_box.set_box_extent(v(1199, 1199, 360), False)
        _, bounds = nav.get_actor_bounds(False)
        scale = nav.get_actor_scale3d()
        assert min(bounds.x, bounds.y, bounds.z) > 0
        # Keep the dynamic envelope over the holding room and both route geometries.
        nav.set_actor_scale3d(v(scale.x * 24000 / bounds.x, scale.y * 13800 / bounds.y, scale.z * 420 / bounds.z))
        self.move(nav, v(4000, 10500, 40))
        set_props(recast, runtime_generation=ue.RuntimeGenerationType.DYNAMIC)

        for index, (point, companions, tag) in enumerate(point_groups):
            if tag == "Pickup":
                companions[0].static_mesh_component.set_collision_profile_name("NoCollision")
            self.stage_point(point, companions, tag, v(270, 320, -3910 - index * 1000))
        for index, cache in enumerate(route.loot_caches):
            if str(cache.source_id) == "None":
                set_props(cache, source_id=cache.cache_id)
            self.move(cache, v(-285, -375, -6800 - index * 600))
        if route.campfire:
            hearth = route.campfire
            self.move_group(hearth, [hearth.boundary, *hearth.egress_anchors], v(600, -600, -12000))

        encounter.first_room_volume.set_relative_location(v(0, 0, -16000), False, False)
        encounter.exit_volume.set_relative_location(v(0, 0, -16000), False, False)
        assert self.levels.save_current_level(), self.shell_map
        return world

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

        shapes, role_templates = [], set()
        objectives = {"RequiredEncounter": self.required_id, "WeaponFind": self.reward}
        for (length, corner), (cells, path, edges, room_templates) in self.shapes.items():
            slots = []
            for name in path:
                x, y = cells[name]
                role = ROLES.get(name, "Passage" if name.startswith("Passage") else name)
                template = room_templates[name]
                role_templates.add((role, template))
                slots.append(ue.GirlSaviorExpeditionAssemblySlot(
                    slot_id=self.slot_id(name), role_id=role, grid_center=ue.IntPoint(x * GRID_CELLS, y * GRID_CELLS),
                    maximum_footprint=ue.IntPoint(GRID_CELLS, GRID_CELLS), required_variant_id=self.variant_id(role, template),
                    **({"objective_id": objectives[name]} if name in objectives else {})))
            links = []
            for first, second in edges:
                gated = (first, second) == ("RequiredEncounter", "WeaponFind")
                connection = "Gate.Find" if gated else f"Join.{first}.{second}"
                links.append(ue.GirlSaviorExpeditionAssemblyLink(
                    connection_id=self.slot_id(connection), first_slot_id=self.slot_id(first),
                    second_slot_id=self.slot_id(second), insert_kind=(ue.GirlSaviorRoomInsert.GATE if gated else ue.GirlSaviorRoomInsert.ARCH)))
            shapes.append(ue.GirlSaviorExpeditionAssemblyShape(
                shape_id=self.shape_id(length, corner), path_length=length, slots=slots, links=links,
                primary_path=[self.slot_id(name) for name in path]))

        variants = [ue.GirlSaviorExpeditionAssemblyVariant(
            variant_id=self.variant_id(role, template), family_id=self.slot_id(f"Family.{role}"),
            type=ue.GirlSaviorExpeditionRoomContentType.QUIET, wave_mode=ue.GirlSaviorExpeditionWaveMode.AUTHORED,
            tier=1, template_ids=[template_id(template)], allowed_slot_roles=[role])
            for role, template in sorted(role_templates)]
        return templates, shapes, variants

    def author(self, definition):
        ue = self.ue
        shell = self.create_shell()
        if self.assets.does_asset_exist(self.catalog_path):
            catalog = self.load_asset(self.catalog_path)
        else:
            factory = ue.DataAssetFactory()
            set_props(factory, data_asset_class=ue.GirlSaviorExpeditionAssemblyCatalog.static_class())
            catalog = ue.AssetToolsHelpers.get_asset_tools().create_asset(self.catalog_name, DATA_ROOT, ue.DataAsset, factory)
        assert isinstance(catalog, ue.GirlSaviorExpeditionAssemblyCatalog), self.catalog_path
        templates, shapes, variants = self.catalog_records()
        catalog.modify()
        set_props(catalog, mission_id=self.mission_id, objective_id=self.reward, region_id=self.region_id, revision=1,
                  required_weapon_encounter_ids=[self.required_id], profile=ue.GirlSaviorExpeditionSelectionProfile.WEAPON_SEARCH,
                  standard=self.load_asset(f"{DATA_ROOT}/DA_ExpeditionRoomConnectionStandard"), destination_map=shell,
                  fallback_definition=definition, templates=templates, shapes=shapes, variants=variants)
        errors = list(catalog.get_assembly_validation_errors())
        assert not errors, errors
        assert self.assets.save_loaded_asset(catalog, False), self.catalog_path
        route = self.only_actor(ue.GirlSaviorExpeditionRoute)
        route.modify()
        set_props(route, generated_assembly_catalog=catalog)
        assert self.levels.save_current_level(), self.shell_map
        self.load_level("/Game/Maps/Demo")

    def verify_fallback(self, definition):
        ue = self.ue
        assert str(definition.mission_id) == self.mission_id and str(definition.reward_weapon_id) == self.reward
        assert definition.destination_map.get_path_name() == self.map_object_path(self.source_map)
        self.region_id = str(definition.region_id)
        if self.region_id == "None":
            self.region_id = "Abyss.Start"
        world = self.load_level(self.source_map)
        route = self.only_actor(ue.GirlSaviorExpeditionRoute)
        assert str(route.mission_id) == self.mission_id
        encounter = self.only_actor(ue.GirlSaviorCombatEncounter)
        self.enemy_groups(encounter, staged=False)
        return self.payload_signature(self.payload(world, route))

    @staticmethod
    def payload_signature(actors):
        signature = []
        for actor in actors:
            if hasattr(actor, "cache_id"):
                signature.append((str(actor.cache_id), actor.cache_definition.get_path_name()))
            elif hasattr(actor, "source_id"):
                signature.append(str(actor.source_id))
            else:
                signature.append(actor.get_class().get_path_name())
        return signature

    def verify(self, definition, fallback_payload):
        ue = self.ue
        catalog = self.load_asset(self.catalog_path)
        errors = list(catalog.get_assembly_validation_errors())
        assert not errors, errors
        assert (str(catalog.mission_id), str(catalog.objective_id), str(catalog.region_id), catalog.revision) == (
            self.mission_id, self.reward, self.region_id, 1)
        assert catalog.profile == ue.GirlSaviorExpeditionSelectionProfile.WEAPON_SEARCH
        assert catalog.fallback_definition == definition
        assert list(map(str, catalog.required_weapon_encounter_ids)) == [self.required_id]
        saved_shapes = {str(shape.shape_id): shape for shape in catalog.shapes}
        assert len(catalog.shapes) == len(saved_shapes) == len(self.shapes)
        for (length, corner), (cells, path, edges, _) in self.shapes.items():
            shape = saved_shapes[self.shape_id(length, corner)]
            assert shape.path_length == length and list(map(str, shape.primary_path)) == list(map(self.slot_id, path))
            assert not shape.alternate_path and str(shape.pocket_slot_id) == "None"
            assert {str(slot.slot_id): (slot.grid_center.x, slot.grid_center.y) for slot in shape.slots} == {
                self.slot_id(name): (x * GRID_CELLS, y * GRID_CELLS) for name, (x, y) in cells.items()}
            assert [(str(link.first_slot_id), str(link.second_slot_id)) for link in shape.links] == [
                (self.slot_id(first), self.slot_id(second)) for first, second in edges]
            assert {str(slot.role_id): str(slot.objective_id) for slot in shape.slots if str(slot.objective_id) != "None"} == {
                "RequiredEncounter": self.required_id, "WeaponFind": self.reward}
            gates = [link for link in shape.links if link.insert_kind == ue.GirlSaviorRoomInsert.GATE]
            assert len(gates) == 1 and str(gates[0].first_slot_id) == self.slot_id("RequiredEncounter")
            assert str(gates[0].second_slot_id) == self.slot_id("WeaponFind")
        shell = self.load_level(self.shell_map)
        route = self.only_actor(ue.GirlSaviorExpeditionRoute)
        encounter = self.only_actor(ue.GirlSaviorCombatEncounter)
        assert catalog.destination_map == shell and str(route.mission_id) == self.mission_id
        assert route.get_editor_property("generated_assembly_catalog") == catalog
        assert self.payload_signature(self.payload(shell, route)) == fallback_payload
        assert all(str(cache.source_id) == str(cache.cache_id) for cache in route.loot_caches)
        self.enemy_groups(encounter, staged=True)
        assert all(not encounter.get_editor_property(name) for name in ("rooms", "placed_targets", "waves_enabled", "wave_settings"))
        shell_actors = self.actors.get_all_level_actors()
        assert not any(isinstance(actor, ue.GirlSaviorExpeditionRoomModule) for actor in shell_actors)
        for tag, count in (("Ward", 2), ("Early", 2), ("Final", 2), ("Pickup", 1)):
            assert sum(actor.actor_has_tag(f"GeneratedWeapon.{tag}Companion") for actor in shell_actors) == count
        return catalog, sorted(saved_shapes)

    def run(self, mode):
        ue = self.ue
        policies = ue.GirlSaviorExpeditionLaunchPolicy
        assert mode in ("Author", "Verify", "Activate"), mode
        assert not self.levels.is_in_play_in_editor()
        assert not ue.EditorLoadingAndSavingUtils.get_dirty_map_packages()
        definition = self.load_asset(self.definition_path)
        fallback_payload = self.verify_fallback(definition)
        policy = definition.launch_policy
        if mode in ("Author", "Activate"):
            assert policy.policy == policies.AUTHORED, (mode, policy.policy)
        if mode == "Author":
            self.author(definition)
        catalog, shapes = self.verify(definition, fallback_payload)
        if mode == "Activate":
            set_props(policy, policy=policies.GENERATED, assembly_catalog=catalog, teaching_room_ids=[])
            definition.modify()
            set_props(definition, launch_policy=policy)
            assert self.assets.save_loaded_asset(definition, False), self.definition_path
        policy = definition.launch_policy
        assert policy.policy in (policies.AUTHORED, policies.GENERATED)
        if policy.policy == policies.GENERATED:
            assert policy.assembly_catalog == catalog and not policy.teaching_room_ids
        if expected := os.environ.get("GS_STEP30_EXPECT_POLICY"):
            assert expected in ("Authored", "Generated"), expected
            assert policy.policy == getattr(policies, expected.upper())
        result = {"mode": mode, "card": self.reward, "policy": str(policy.policy), "catalog": catalog.get_path_name(),
                  "shell": self.shell_map, "fallback": self.source_map, "pickup": self.pickup_id, "shapes": shapes}
        if output := os.environ.get("GS_STEP30_RESULT"):
            path = Path(output)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(json.dumps(result, indent=2), encoding="utf-8")
        ue.log(f"GIRLSAVIOR_STEP30_WEAPON_{mode.upper()}_PASS {json.dumps(result)}")


if __name__ == "__main__":
    authoring = WeaponAuthoring(os.environ.get("GS_STEP30_CARD", "Shotgun"))
    try:
        authoring.run(os.environ.get("GS_STEP30_MODE", "Verify"))
    finally:
        if os.environ.get("GS_STEP30_QUIT_EDITOR") == "1":
            authoring.ue.SystemLibrary.quit_editor()
