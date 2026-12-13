"""Save or independently read back the Step 28 Liora launch policy."""

import os

import unreal


ROOT = "/Game/Data/DataAssets/Expeditions/"
DEFINITION = ROOT + "DA_Expedition_RescueLiora"
CATALOG = ROOT + "DA_ExpeditionAssembly_RescueLioraPuzzles"
ROOMS = ["Rescue.Liora.IntroPursuer", "Rescue.Liora.IntroShooter", "Rescue.Liora.IntroCharger"]


definition = unreal.load_asset(DEFINITION)
catalog = unreal.load_asset(CATALOG)
assert definition and catalog
assert str(definition.get_editor_property("mission_id")) == "Rescue.Liora"
assert str(catalog.get_editor_property("mission_id")) == "Rescue.Liora"
policy = definition.get_editor_property("launch_policy")
expected = unreal.GirlSaviorExpeditionLaunchPolicy.AUTHORED_TEACHING_THEN_GENERATED

if os.environ.get("GS_STEP28_POLICY_MODE") == "Save":
    policy.set_editor_property("policy", expected)
    policy.set_editor_property("assembly_catalog", catalog)
    policy.set_editor_property("teaching_room_ids", [unreal.Name(room_id) for room_id in ROOMS])
    definition.set_editor_property("launch_policy", policy)
    assert unreal.EditorAssetLibrary.save_loaded_asset(definition, only_if_is_dirty=False)

policy = definition.get_editor_property("launch_policy")
assert policy.get_editor_property("policy") == expected
assert policy.get_editor_property("assembly_catalog") == catalog
assert list(map(str, policy.get_editor_property("teaching_room_ids"))) == ROOMS
unreal.log("GIRLSAVIOR_STEP28_POLICY_VERIFIED")
