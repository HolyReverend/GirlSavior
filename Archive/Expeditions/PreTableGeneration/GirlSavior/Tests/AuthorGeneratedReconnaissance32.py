"""Author and independently reread the saved Step 32 survey route."""

import hashlib
import json
import os
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from AuthorGeneratedResourceGathering29 import (
    DATA_ROOT, GRID_CELLS, HOLDING_CENTER, MODULE_ROOT, WAVE_ROOT,
    GatheringAuthoring, set_props, template_for, template_id,
)


MISSION = "Reconnaissance.Borderland"
OBJECTIVE = f"{MISSION}.Survey"
GATE = f"{MISSION}.Gate.Final"
LANDMARKS = {name: f"{MISSION}.Marker.{name}" for name in ("First", "Second")}
COMPANIONS = {
    "Ward": ("SupplyVault_SafeNavExclusion", "SupplyVault_SafeProjectilePanel"),
    "Early": ("SupplyVault_EarlyExitMark", "SupplyVault_EarlyExitLight",
              "Early Exit Chevron Left", "Early Exit Chevron Right"),
    "Final": ("SupplyVault_FinalExitMark", "SupplyVault_FinalExitLight"),
    "First": ("Survey Pillar Base", "Survey Pillar Shaft", "First Survey Confirmation", "First Survey Approach Mark"),
    "Second": ("Survey Stand Base", "Survey Stand Top", "Second Survey Confirmation", "Second Survey Approach Mark"),
}
PARKED_HEIGHTS = {"Early": -3900, "Final": -4900, "First": -5900, "Second": -6900}
WAVES = {"Approach": "Pursuer", "Traverse": "Shooter"}


def slot_id(name):
    return f"{MISSION}.Generated.{name}"


def shape_id(length, turned):
    return slot_id(f"Path{length}.{'Turn' if turned else 'Straight'}")


def variant_id(role, template, wave):
    return slot_id(f"Variant.{role}.{template}.{wave or 'Quiet'}")


def geometry(length, turned):
    path = ["Start", "Approach", "EarlyExit", "First", "Traverse",
            *(f"Passage{i}" for i in range(1, length - 6)), "Second", "FinalExit"]
    assert len(path) == length
    cells = {name: (index, 0) for index, name in enumerate(path)}
    if turned:
        # Keep the ward and refuge on +X. Turn after the first landmark and turn back
        # toward +X before the second to retain the original forward exit direction.
        for index, name in enumerate(path[4:-2], start=4):
            cells[name] = (3, index - 3)
        traverse_height = cells[path[-3]][1]
        cells["Second"], cells["FinalExit"] = (4, traverse_height), (5, traverse_height)
    edges = list(zip(path, path[1:]))
    openings = {name: set() for name in path}
    for first, second in edges:
        ax, ay = cells[first]
        bx, by = cells[second]
        dx, dy = bx - ax, by - ay
        assert abs(dx) + abs(dy) == 1, (first, second)
        openings[first].add((dx, dy))
        openings[second].add((-dx, -dy))
    assert len(set(cells.values())) == length
    assert openings["Start"] == {(1, 0)}
    return cells, path, edges, {name: template_for(sides) for name, sides in openings.items()}


class ReconnaissanceAuthoring(GatheringAuthoring):
    def __init__(self):
        super().__init__("Starting")
        self.catalog_name = "DA_ExpeditionAssembly_ReconnaissanceBorderland"
        self.catalog_path = f"{DATA_ROOT}/{self.catalog_name}"
        self.definition_path = f"{DATA_ROOT}/DA_Expedition_ReconnaissanceBorderland"
        self.source_map = "/Game/Maps/TestMaps/ReconnaissanceBorderland"
        self.shell_map = f"{self.source_map}Generated"
        self.profile = self.ue.GirlSaviorExpeditionSelectionProfile.RECONNAISSANCE
        tuning = self.load_asset(f"{DATA_ROOT}/TypeProfiles/DA_ExpeditionType_Reconnaissance").settings.tuning
        assert tuning.type == self.profile
        assert (tuning.minimum_path_length, tuning.maximum_path_length) == (9, 12)
        self.shapes = {(length, turned): geometry(length, turned)
                       for length in range(tuning.minimum_path_length, tuning.maximum_path_length + 1)
                       for turned in (False, True)}

    def payload(self, world):
        ue = self.ue
        route = self.only_actor(ue.GirlSaviorExpeditionRoute)
        encounter = self.only_actor(ue.GirlSaviorCombatEncounter)
        binding = route.get_editor_property("fixed_reconnaissance_route")
        assert str(route.mission_id) == MISSION
        assert not route.campfire and not route.rescue_portal and not route.weapon_pickup and not route.loot_caches
        labels = {actor.get_actor_label(): actor for actor in self.actors.get_all_level_actors()}
        anchors = {
            "Ward": encounter.get_editor_property("safe_area"),
            "Early": route.early_extraction, "Final": route.final_extraction,
            "First": binding.get_editor_property("first_landmark"),
            "Second": binding.get_editor_property("second_landmark"),
        }
        groups = {name: (anchor, [labels[label] for label in COMPANIONS[name]]) for name, anchor in anchors.items()}
        assert anchors["Ward"] == labels["SupplyVault_SafePocket"]
        for name in ("Early", "Final"):
            assert str(anchors[name].source_id) == f"{MISSION}.Exit.{name}"
        for name, source in LANDMARKS.items():
            landmark = anchors[name]
            assert str(landmark.source_id) == source
            assert landmark.get_editor_property("interaction_kind") == ue.GirlSaviorExpeditionInteractionKind.RECONNAISSANCE_LANDMARK
            assert landmark.get_editor_property("surveyed_marker") == labels[f"{name} Survey Confirmation"]
            assert landmark.get_editor_property("landmark_activation_sound")
        assert all(actor.get_path_name().startswith(world.get_path_name() + ":")
                   for anchor, companions in groups.values() for actor in (anchor, *companions))
        return route, encounter, labels, groups

    @staticmethod
    def group_transforms(anchor, companions):
        origin = anchor.get_actor_location()
        return {actor.get_actor_label(): (actor.get_actor_location() - origin, actor.get_actor_rotation(),
                                          actor.get_actor_scale3d())
                for actor in (anchor, *companions)}

    def verify_fallback(self, definition):
        assert str(definition.mission_id) == MISSION
        survey = definition.reconnaissance
        assert str(survey.target_region_id) == "Abyss.Borderland"
        assert (str(survey.objective_id), str(survey.first_landmark_id), str(survey.second_landmark_id)) == (
            OBJECTIVE, LANDMARKS["First"], LANDMARKS["Second"])
        assert str(survey.map_find_instance_id) == f"{MISSION}.Map"
        assert definition.destination_map.get_path_name() == self.map_object_path(self.source_map)
        self.region_id = str(definition.region_id)
        assert self.region_id == "Abyss.Start"
        world = self.load_level(self.source_map)
        route, _, labels, groups = self.payload(world)
        binding = route.get_editor_property("fixed_reconnaissance_route")
        layout = binding.get_editor_property("layout")
        assert layout and str(binding.get_editor_property("final_gate_connection_id")) == GATE
        assert not list(layout.get_layout_validation_errors())
        self.authored_transforms = {name: self.group_transforms(anchor, companions)
                                    for name, (anchor, companions) in groups.items()}
        anchor, companions = groups["Ward"]
        self.authored_transforms["Ward"] = self.group_transforms(anchor, [labels["SupplyVault_PlayerStart"], *companions])

    def parked_location(self, group):
        if group == "Ward":
            return self.vector(*HOLDING_CENTER) + self.vector(-805, 0, 100)
        return self.vector(0, 0, PARKED_HEIGHTS[group])

    def create_shell(self):
        ue, v = self.ue, self.vector
        if self.assets.does_asset_exist(self.shell_map):
            return self.load_level(self.shell_map)
        assert self.levels.new_level_from_template(self.shell_map, self.source_map), self.shell_map
        world = self.editor.get_editor_world()
        assert world.get_path_name() == self.map_object_path(self.shell_map)
        route, encounter, labels, groups = self.payload(world)
        recast = self.only_actor(ue.RecastNavMesh)
        nav = labels["SupplyVault_NavBounds"]
        player_start = labels["SupplyVault_PlayerStart"]
        kept = {route, encounter, recast, nav, player_start, self.only_actor(ue.GirlSaviorCombatFeedbackPresenter)}
        kept.update(labels[name] for name in ("SupplyVault_Directional", "SupplyVault_SkyFill", "SupplyVault_FixedExposure"))
        for name, (anchor, companions) in groups.items():
            kept.update((anchor, *companions))
            self.move_group(anchor, [player_start, *companions] if name == "Ward" else companions,
                            self.parked_location(name))
            for actor in companions:
                self.add_tag(actor, f"GeneratedReconnaissance.{name}Companion")
        binding = ue.GirlSaviorFixedReconnaissanceRouteBindings()
        set_props(binding,
            first_landmark=groups["First"][0], second_landmark=groups["Second"][0])
        set_props(route, fixed_reconnaissance_route=binding, checkpoint_landmarks={})
        set_props(encounter, rooms=[], placed_targets=[], placed_enemies=[], waves_enabled=False)
        for actor in sorted(self.actors.get_all_level_actors(), key=lambda actor: actor.get_attach_parent_actor() is None):
            if actor not in kept and not isinstance(actor, (ue.WorldSettings, ue.LevelScriptActor)):
                assert self.actors.destroy_actor(actor), actor.get_actor_label()

        holding = v(*HOLDING_CENTER)
        self.holding_box("floor", holding + v(0, 0, -20), (2400, 2400, 40))
        for x, y in ((1, 0), (0, 1), (-1, 0), (0, -1)):
            self.holding_box(f"wall {x} {y}", holding + v(x * 1180, y * 1180, 175),
                             (40, 2400, 350) if x else (2400, 40, 350))
        camera = self.spawn(ue.GirlSaviorCameraRoomBounds, "Generated Reconnaissance holding camera", holding)
        camera.membership_box.set_box_extent(v(1199, 1199, 360), False)
        _, extent = nav.get_actor_bounds(False)
        scale = nav.get_actor_scale3d()
        assert min(extent.x, extent.y, extent.z) > 0
        nav.set_actor_scale3d(v(scale.x * 24900 / extent.x, scale.y * 10200 / extent.y, scale.z * 420 / extent.z))
        self.move(nav, v(4300, 7100, 40))
        set_props(recast, runtime_generation=ue.RuntimeGenerationType.DYNAMIC)
        encounter.first_room_volume.set_relative_location(v(0, 0, -16000), False, False)
        encounter.exit_volume.set_relative_location(v(0, 0, -16000), False, False)
        return world

    def holding_box(self, label, center, dimensions):
        ue = self.ue
        actor = self.spawn(ue.StaticMeshActor, f"Generated Reconnaissance holding {label}", center)
        mesh = actor.static_mesh_component
        assert mesh.set_static_mesh(self.load_asset("/Engine/BasicShapes/Cube")), label
        actor.set_actor_scale3d(self.vector(*(length / 100 for length in dimensions)))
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

        shapes, variants = [], {}
        for (length, turned), (cells, path, edges, room_templates) in self.shapes.items():
            slots = []
            for name in path:
                x, y = cells[name]
                role = "ReconLandmark" if name in LANDMARKS else "Passage" if name.startswith("Passage") else name
                template, wave = room_templates[name], WAVES.get(name)
                key = variant_id(role, template, wave)
                if key not in variants:
                    variants[key] = self.variant(key, role, template, wave)
                slots.append(ue.GirlSaviorExpeditionAssemblySlot(
                    slot_id=slot_id(name), role_id=role, grid_center=ue.IntPoint(x * GRID_CELLS, y * GRID_CELLS),
                    maximum_footprint=ue.IntPoint(GRID_CELLS, GRID_CELLS), required_variant_id=key,
                    **({"objective_id": LANDMARKS[name]} if name in LANDMARKS else {})))
            links = []
            for first, second in edges:
                gated = (first, second) == ("Second", "FinalExit")
                links.append(ue.GirlSaviorExpeditionAssemblyLink(
                    connection_id=GATE if gated else slot_id(f"Join.{first}.{second}"),
                    first_slot_id=slot_id(first), second_slot_id=slot_id(second),
                    insert_kind=ue.GirlSaviorRoomInsert.GATE if gated else ue.GirlSaviorRoomInsert.ARCH))
            shapes.append(ue.GirlSaviorExpeditionAssemblyShape(
                shape_id=shape_id(length, turned), path_length=length, slots=slots, links=links,
                primary_path=[slot_id(name) for name in path]))
        return templates, shapes, [variants[key] for key in sorted(variants)]

    def variant(self, key, role, template, wave):
        ue = self.ue
        content = ue.GirlSaviorExpeditionRoomContentType
        mode = ue.GirlSaviorExpeditionWaveMode
        return ue.GirlSaviorExpeditionAssemblyVariant(
            variant_id=key, family_id=slot_id(f"Family.{role}.{wave or 'Quiet'}"),
            type=content.ORDINARY if wave else content.QUIET,
            wave_mode=mode.ORDINARY if wave else mode.AUTHORED,
            tier=1, template_ids=[template_id(template)], allowed_slot_roles=[role],
            wave_profile=self.load_asset(f"{WAVE_ROOT}/DA_WaveProfile_{wave}") if wave else None,
            pursuing_threat_ids=[wave] if wave else [], usable_approaches=2 if wave else 0,
            minimum_usable_approaches=1 if wave else 0, room_capacity=8 if wave else 0,
            approach_capacity=4 if wave else 0)

    def author(self, definition):
        ue = self.ue
        shell = self.create_shell()
        encounter = self.only_actor(ue.GirlSaviorCombatEncounter)
        set_props(encounter, wave_settings=self.load_asset(f"{WAVE_ROOT}/DA_CombatWaveSettings"))
        assert len(encounter.get_editor_property("enemy_classes")) >= 2
        if self.assets.does_asset_exist(self.catalog_path):
            catalog = self.load_asset(self.catalog_path)
        else:
            factory = ue.DataAssetFactory()
            set_props(factory, data_asset_class=ue.GirlSaviorExpeditionAssemblyCatalog.static_class())
            catalog = ue.AssetToolsHelpers.get_asset_tools().create_asset(self.catalog_name, DATA_ROOT, ue.DataAsset, factory)
        assert isinstance(catalog, ue.GirlSaviorExpeditionAssemblyCatalog), self.catalog_path
        templates, shapes, variants = self.catalog_records()
        catalog.modify()
        set_props(catalog, mission_id=MISSION, objective_id=OBJECTIVE, region_id=self.region_id, revision=1,
                  profile=self.profile, standard=self.load_asset(f"{DATA_ROOT}/DA_ExpeditionRoomConnectionStandard"),
                  destination_map=shell, fallback_definition=definition, templates=templates, shapes=shapes, variants=variants)
        assert not (errors := list(catalog.get_assembly_validation_errors())), errors
        assert self.assets.save_loaded_asset(catalog, False), self.catalog_path
        set_props(self.only_actor(ue.GirlSaviorExpeditionRoute), generated_assembly_catalog=catalog)
        assert self.levels.save_current_level(), self.shell_map
        self.load_level("/Game/Maps/Demo")

    def verify(self, definition):
        ue = self.ue
        catalog = self.load_asset(self.catalog_path)
        assert (str(catalog.mission_id), str(catalog.objective_id), str(catalog.region_id), catalog.revision) == (
            MISSION, OBJECTIVE, self.region_id, 1)
        assert catalog.profile == self.profile and catalog.fallback_definition == definition
        assert not (errors := list(catalog.get_assembly_validation_errors())), errors
        expected_templates, expected_shapes, expected_variants = self.catalog_records()
        assert [(str(template.template_id), template.module_class) for template in catalog.templates] == [
            (str(template.template_id), template.module_class) for template in expected_templates]
        assert [self.shape_signature(shape) for shape in catalog.shapes] == [
            self.shape_signature(shape) for shape in expected_shapes]
        assert [self.variant_signature(variant) for variant in catalog.variants] == [
            self.variant_signature(variant) for variant in expected_variants]
        shell = self.load_level(self.shell_map)
        route, encounter, labels, groups = self.payload(shell)
        assert catalog.destination_map == shell and route.get_editor_property("generated_assembly_catalog") == catalog
        binding = route.get_editor_property("fixed_reconnaissance_route")
        assert not binding.get_editor_property("layout") and not route.get_editor_property("checkpoint_landmarks")
        assert all(str(binding.get_editor_property(name)) == "None" for name in (
            "early_hub_room_id", "first_landmark_room_id", "second_landmark_room_id", "final_gate_connection_id"))
        assert all(not encounter.get_editor_property(name) for name in ("rooms", "placed_enemies", "placed_targets", "waves_enabled"))
        assert encounter.get_editor_property("wave_settings") == self.load_asset(f"{WAVE_ROOT}/DA_CombatWaveSettings")
        assert self.only_actor(ue.RecastNavMesh).get_editor_property("runtime_generation") == ue.RuntimeGenerationType.DYNAMIC
        assert not any(isinstance(actor, (ue.GirlSaviorExpeditionRoomModule, ue.GirlSaviorCombatRoom,
                                          ue.GirlSaviorRoomConnectionLayout, ue.GirlSaviorCombatDoor))
                       for actor in labels.values())
        for name, (anchor, companions) in groups.items():
            assert {actor.get_actor_label() for actor in labels.values()
                    if actor.actor_has_tag(f"GeneratedReconnaissance.{name}Companion")} == set(COMPANIONS[name])
            assert (anchor.get_actor_location() - self.parked_location(name)).length() < 0.1, name
            observed = self.group_transforms(anchor, [labels["SupplyVault_PlayerStart"], *companions] if name == "Ward" else companions)
            for label, (offset, rotation, scale) in observed.items():
                saved_offset, saved_rotation, saved_scale = self.authored_transforms[name][label]
                assert (offset - saved_offset).length() < 0.1 and rotation == saved_rotation and scale == saved_scale, label
        return catalog, [str(shape.shape_id) for shape in catalog.shapes]

    @staticmethod
    def shape_signature(shape):
        return (
            str(shape.shape_id), shape.path_length, list(map(str, shape.primary_path)),
            list(map(str, shape.alternate_path)), str(shape.pocket_slot_id),
            [(str(slot.slot_id), str(slot.role_id), str(slot.objective_id), slot.grid_center.x, slot.grid_center.y,
              str(slot.required_variant_id)) for slot in shape.slots],
            [(str(link.connection_id), str(link.first_slot_id), str(link.second_slot_id), link.insert_kind)
             for link in shape.links],
        )

    @staticmethod
    def variant_signature(variant):
        return (str(variant.variant_id), variant.type, variant.wave_mode, variant.wave_profile,
                list(map(str, variant.template_ids)), list(map(str, variant.allowed_slot_roles)),
                list(map(str, variant.pursuing_threat_ids)), variant.usable_approaches,
                variant.minimum_usable_approaches, variant.room_capacity, variant.approach_capacity)

    def run(self, mode):
        ue = self.ue
        policies = ue.GirlSaviorExpeditionLaunchPolicy
        assert mode in ("Author", "Verify", "Activate"), mode
        assert not self.levels.is_in_play_in_editor()
        assert not ue.EditorLoadingAndSavingUtils.get_dirty_map_packages()
        content_dir = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_content_dir()))
        source_file = content_dir / "Maps/TestMaps/ReconnaissanceBorderland.umap"
        source_hash = hashlib.sha256(source_file.read_bytes()).hexdigest()
        definition = self.load_asset(self.definition_path)
        self.verify_fallback(definition)
        if mode == "Author":
            self.author(definition)
        catalog, shapes = self.verify(definition)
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
        if expected := os.environ.get("GS_STEP32_EXPECT_POLICY"):
            assert expected in ("Authored", "Generated") and policy.policy == getattr(policies, expected.upper())
        assert definition.destination_map.get_path_name() == self.map_object_path(self.source_map)
        assert hashlib.sha256(source_file.read_bytes()).hexdigest() == source_hash
        result = {"mode": mode, "mission": MISSION, "objective": OBJECTIVE, "policy": str(policy.policy),
                  "catalog": catalog.get_path_name(), "shell": self.shell_map, "fallback": self.source_map,
                  "fallback_sha256": source_hash, "shapes": shapes}
        if output := os.environ.get("GS_STEP32_RESULT"):
            report_path = Path(output)
            report_path.parent.mkdir(parents=True, exist_ok=True)
            report_path.write_text(json.dumps(result, indent=2), encoding="utf-8")
        ue.log(f"GIRLSAVIOR_STEP32_RECONNAISSANCE_{mode.upper()}_PASS {json.dumps(result)}")


if __name__ == "__main__":
    authoring = ReconnaissanceAuthoring()
    try:
        authoring.run(os.environ.get("GS_STEP32_MODE", "Verify"))
    finally:
        if os.environ.get("GS_STEP32_QUIT_EDITOR") == "1":
            authoring.ue.SystemLibrary.quit_editor()
