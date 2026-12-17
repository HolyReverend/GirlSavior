import os,runpy,unreal,sys
from pathlib import Path
sys.dont_write_bytecode=True
os.environ['GS_CHEST_MODE']='Material'
runpy.run_path(str(Path(unreal.Paths.project_dir())/'Tests/AuthorAbyssChest.py'), run_name='__main__')
unreal.log("CHEST_Material_OK")
