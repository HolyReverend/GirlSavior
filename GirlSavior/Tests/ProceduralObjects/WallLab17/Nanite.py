import unreal as ue
a=ue.EditorAssetLibrary
g=ue.MaterialEditingLibrary
f='/Game/WallLab/'
orig='/Game/Art/Materials/Expeditions/'
from pathlib import Path
assert (Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))/'Lab.uproject').is_file()
s=a.load_asset(f+'SM_Ashlar')
assert s
ue.log('SAVED NANITE '+str(s.get_num_nanite_triangles()))
mat=a.load_asset(f+'M_N') if a.does_asset_exist(f+'M_N') else a.duplicate_asset(orig+'M_AbyssWall',f+'M_N')
mat.modify()
base=a.load_asset(orig+'M_AbyssWall')
base.modify()
base.set_editor_property('used_with_nanite', True)
g.recompile_material(base)
assert a.save_loaded_asset(base,False)
mat.set_editor_property('used_with_nanite',True)
mat.set_editor_property('enable_tessellation',True)
scale=mat.get_editor_property('displacement_scaling')
scale.set_editor_property('magnitude',2.4)
scale.set_editor_property('center',.5)
mat.set_editor_property('displacement_scaling',scale)
prop=ue.MaterialProperty.MP_DISPLACEMENT
if not g.get_material_property_input_node(mat,prop):
 uv=g.create_material_expression(mat,ue.MaterialExpressionTextureCoordinate,-1050,2500)
 uv.set_editor_property('coordinate_index',1)
 tex=g.create_material_expression(mat,ue.MaterialExpressionTextureSample,-650,2500)
 tex.set_editor_property('texture',a.load_asset(f+'T_Ashlar'))
 tex.set_editor_property('sampler_type',ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
 assert g.connect_material_expressions(uv,'',tex,'UVs')
 assert g.connect_material_property(tex,'A',prop)
g.recompile_material(mat)
assert a.save_loaded_asset(mat,False)
mi=a.load_asset(f+'MI_N') if a.does_asset_exist(f+'MI_N') else a.duplicate_asset(orig+'MI_AbyssWall',f+'MI_N')
g.set_material_instance_parent(mi,mat)
g.update_material_instance(mi)
assert a.save_loaded_asset(mi,False)
ue.log('TESS SETUP OK')
