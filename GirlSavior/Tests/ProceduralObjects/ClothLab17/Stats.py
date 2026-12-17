import unreal as ue,json
from pathlib import Path
r=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).parent
rows={}
for key in 'M0 M1 M2 M3 M4 M5 C D G'.split():
 item=ue.load_asset('/Game/Cloth/MI_'+key)
 st=ue.MaterialEditingLibrary.get_statistics(item)
 rows[key]={v:st.get_editor_property(v) for v in ['num_vertex_shader_instructions','num_pixel_shader_instructions','num_vertex_texture_samples','num_pixel_texture_samples','num_samplers']}
 ue.log('LAB STATS '+key+' '+str(rows[key]))
 (r/'ShaderStats.json').write_text(json.dumps(rows,indent=2))
