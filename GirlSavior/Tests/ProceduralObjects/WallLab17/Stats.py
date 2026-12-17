import unreal as ue,json
from pathlib import Path
r=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).parent
rows={}
for key in 'ABCDEFGN':
 item=ue.load_asset('/Game/WallLab/MI_'+key if key!='A' else '/Game/Art/Materials/Expeditions/MI_AbyssWall')
 if not item: continue
 parent=item.get_editor_property('parent')
 graph=ue.MaterialEditingLibrary
 node=graph.get_material_property_input_node(parent,ue.MaterialProperty.MP_BASE_COLOR)
 if key in 'BCDEG':
    sources=dict(zip(graph.get_material_expression_input_names(node),graph.get_inputs_for_material_expression(parent,node),strict=True))
    assert sources['Ashlar'].get_editor_property('texture').get_name()=='T_Ashlar'
 if key=='N':
    assert parent.get_editor_property('enable_tessellation') and graph.get_material_property_input_node(parent,ue.MaterialProperty.MP_DISPLACEMENT)
 st=ue.MaterialEditingLibrary.get_statistics(item)
 rows[key]={v:st.get_editor_property(v) for v in ['num_vertex_shader_instructions','num_pixel_shader_instructions','num_vertex_texture_samples','num_pixel_texture_samples','num_samplers']}
 ue.log('LAB STATS '+key+' '+str(rows[key]))
 (r/'ShaderStats.json').write_text(json.dumps(rows,indent=2))
