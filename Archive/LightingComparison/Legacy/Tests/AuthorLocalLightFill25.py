"""Create and verify the shared projection material for the Step 25 trial."""

import unreal


DIRECTORY = "/Game/Art/Materials/Expeditions/LightingComparison"
NAME = "M_LocalLightFill"
PATH = f"{DIRECTORY}/{NAME}"


def author_material():
    assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    materials = unreal.MaterialEditingLibrary
    material = assets.load_asset(PATH) if assets.does_asset_exist(PATH) else None
    if material is None:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            NAME, DIRECTORY, unreal.Material, unreal.MaterialFactoryNew()
        )
        if material is None:
            raise RuntimeError(f"Could not create {PATH}")
        material.set_editor_property("material_domain", unreal.MaterialDomain.MD_LIGHT_FUNCTION)
        mask = materials.create_material_expression(
            material, unreal.MaterialExpressionScalarParameter, -240, 0
        )
        mask.set_editor_property("parameter_name", "FillMask")
        mask.set_editor_property("default_value", 1.0)
        if not materials.connect_material_property(mask, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
            raise RuntimeError("Could not connect the fill mask")
        materials.recompile_material(material)
        if not assets.save_loaded_asset(material, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {PATH}")

    if material.get_editor_property("material_domain") != unreal.MaterialDomain.MD_LIGHT_FUNCTION:
        raise RuntimeError(f"{PATH} is not a light function material")
    if "FillMask" not in [str(name) for name in materials.get_scalar_parameter_names(material)]:
        raise RuntimeError(f"{PATH} is missing the FillMask parameter")
    unreal.log(f"STEP 25 LIGHT FUNCTION READY {PATH}")


author_material()
