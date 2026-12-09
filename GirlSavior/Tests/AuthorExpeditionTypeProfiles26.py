"""Author or reread the five shipped expedition type profiles in Unreal Editor."""

import json
import os
from pathlib import Path

import unreal


ROOT = "/Game/Data/DataAssets/Expeditions"
PROFILE_DIR = f"{ROOT}/TypeProfiles"
CATALOG = f"{ROOT}/DA_ExpeditionCatalog"
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)

PROFILES = (
    ("ResourceGathering", unreal.GirlSaviorExpeditionSelectionProfile.RESOURCE_GATHERING, 18, 4),
    ("Reconnaissance", unreal.GirlSaviorExpeditionSelectionProfile.RECONNAISSANCE, 19, 5),
    ("Hunt", unreal.GirlSaviorExpeditionSelectionProfile.HUNT, 20, 6),
    ("WeaponSearch", unreal.GirlSaviorExpeditionSelectionProfile.WEAPON_SEARCH, 21, 7),
    ("Rescue", unreal.GirlSaviorExpeditionSelectionProfile.RESCUE, 22, 8),
)


def load_profile(suffix, expedition_type, author):
    name = f"DA_ExpeditionType_{suffix}"
    path = f"{PROFILE_DIR}/{name}"
    profile = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else None
    if not profile and author:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.GirlSaviorExpeditionTypeProfile)
        profile = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, PROFILE_DIR, unreal.GirlSaviorExpeditionTypeProfile, factory
        )
        assert profile, path
        profile.initialize_baseline(expedition_type)
        assert ASSETS.save_loaded_asset(profile, False), path
    assert profile, path
    return profile


def main():
    mode = os.environ.get("GS_TYPE_PROFILE_MODE", "verify")
    assert mode in ("author", "verify"), mode
    catalog = ASSETS.load_asset(CATALOG)
    assert catalog, CATALOG
    profiles = []
    readback = []
    for suffix, expedition_type, base_rooms, multiplier in PROFILES:
        profile = load_profile(suffix, expedition_type, mode == "author")
        settings = profile.get_editor_property("settings")
        tuning = settings.get_editor_property("tuning")
        assert str(settings.get_editor_property("profile_id")) == suffix, profile.get_path_name()
        assert settings.get_editor_property("revision") == 1, suffix
        assert tuning.get_editor_property("type") == expedition_type, suffix
        assert tuning.get_editor_property("base_path_half_rooms") == base_rooms, suffix
        assert tuning.get_editor_property("mission_multiplier_quarters") == multiplier, suffix
        assert len(tuning.get_editor_property("room_weights")) == 7, suffix
        profiles.append(profile)
        readback.append(
            {"id": suffix, "asset": profile.get_path_name(), "base_path_half_rooms": base_rooms, "multiplier_quarters": multiplier}
        )
    expected = [entry["asset"] for entry in readback]
    saved = [profile.get_path_name() for profile in catalog.get_editor_property("type_profiles")]
    if mode == "author" and saved != expected:
        catalog.set_editor_property("type_profiles", profiles)
        assert ASSETS.save_loaded_asset(catalog, False), CATALOG
        saved = [profile.get_path_name() for profile in catalog.get_editor_property("type_profiles")]
    assert saved == expected, saved
    output = Path(os.environ["GS_TYPE_PROFILE_RESULT"])
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps({"mode": mode, "catalog": catalog.get_path_name(), "profiles": readback}, indent=2), encoding="utf-8")
    unreal.log(f"GS_TYPE_PROFILE_{mode.upper()}_PASS {output}")


main()
