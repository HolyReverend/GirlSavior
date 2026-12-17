import os,runpy,unreal,sys
from pathlib import Path
sys.dont_write_bytecode=True
for name in ["Wall","Door","Floor"]:
    os.environ['GS_'+name.upper()+'_MODE']='Verify'
    runpy.run_path(str(Path(unreal.Paths.project_dir())/'Tests'/('AuthorAbyss'+name+'.py')),run_name='__main__')
    unreal.log("AUDIT_OK "+name)
