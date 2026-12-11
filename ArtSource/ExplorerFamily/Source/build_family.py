"""blender -b -P build_family.py -- 2 /path/to/CesiumMan.glb"""
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

folder=Path(__file__).resolve().parent
family=folder.parent
base=family.parent/"Explorer"/"Source"
sys.path[:0]=[str(folder),str(base)]
from airframe import build as airframe, profile
from cabin import build as cabin
number,reference=sys.argv[sys.argv.index("--")+1:]
number=int(number)
reference=Path(reference).resolve()
assert number in (2,3,4) and reference.is_file()
out=family/f"G{number}"
out.mkdir(exist_ok=True)
spec=profile(number)
variant=SimpleNamespace(output=out,master=f"ODYSSEY_Explorer_G{number}_Master.blend",
                        mannequin=reference,finishes=spec["finishes"],
                        airframe=lambda lod,add:airframe(number,lod,add),
                        flightdeck=lambda lod,add:cabin(number,lod,add))
runpy.run_path(str(base/"build_explorer.py"),init_globals={"explorer_variant":variant})
runpy.run_path(str(base/"check_exports.py"),init_globals={"art_root":out})
