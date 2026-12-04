"""Author and verify the saved experience rules link used by the Camp Table."""

import os

import unreal


ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
RULES_FOLDER = "/Game/Data/DataAssets/Progression"
RULES_NAME = "DA_HeroWeaponProgression"
RULES_PATH = f"{RULES_FOLDER}/{RULES_NAME}"
CAMP_PATH = "/Game/Data/DataAssets/Camp/DA_CampPrototype"


def verify_asset(rules, camp):
    assert isinstance(rules, unreal.GirlSaviorProgressionRules)
    assert camp.get_editor_property("progression_rules") == rules
    settings = rules.get_editor_property("experience_rules")
    assert settings.get_editor_property("experience_per_level") == 60
    assert settings.get_editor_property("maximum_level") == 10
    assert settings.get_editor_property("experience_per_enemy") == 1
    assert settings.get_editor_property("experience_per_objective") == 30
    assert list(settings.get_editor_property("rank_unlock_levels")) == [2, 5, 10]


camp = ASSETS.load_asset(CAMP_PATH)
assert camp
rules = ASSETS.load_asset(RULES_PATH) if ASSETS.does_asset_exist(RULES_PATH) else None
if os.environ.get("GIRLSAVIOR_16A_READBACK_ONLY") != "1":
    if rules is None:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.GirlSaviorProgressionRules.static_class())
        rules = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            RULES_NAME, RULES_FOLDER, unreal.DataAsset, factory
        )
        assert rules and ASSETS.save_loaded_asset(rules)
    if camp.get_editor_property("progression_rules") != rules:
        camp.set_editor_property("progression_rules", rules)
        assert ASSETS.save_loaded_asset(camp)
verify_asset(rules, camp)
unreal.log("GIRLSAVIOR_16A_EXPERIENCE_RULES_VERIFIED")
