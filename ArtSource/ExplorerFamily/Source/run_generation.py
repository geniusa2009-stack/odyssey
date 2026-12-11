"""Build, validate, publish and render one Explorer at a time."""
import argparse
import json
from pathlib import Path
import subprocess

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("generation",type=int,choices=(2,3,4))
parser.add_argument("--blender",type=Path,required=True)
parser.add_argument("--mannequin",type=Path,required=True)
args=parser.parse_args()
src=Path(__file__).resolve().parent
out=src.parent/f"G{args.generation}"
logs=src.parents[2]/"Saved"/"ExplorerFamily"
logs.mkdir(exist_ok=True,parents=True)
master=out/f"ODYSSEY_Explorer_G{args.generation}_Master.blend"
def blender(task,script,arguments,open_master=False):
    cmd=[str(args.blender.resolve()),"-b"]
    if open_master:cmd.append(str(master))
    cmd+=["-t","4","--python-exit-code","5","-P",str(script),"--",*map(str,arguments)]
    logfile=logs/f"G{args.generation}_{task}.log"
    with logfile.open("w") as log:
        result=subprocess.run(cmd,stdout=log,stderr=subprocess.STDOUT)
    if result.returncode:raise SystemExit(logfile.read_text(errors="replace")[-3600:])
    print(f"G{args.generation} {task} complete",flush=True)
blender("model",src/"build_family.py",[args.generation,args.mannequin.resolve()])
qa=json.loads((out/"Checks/Geometry.json").read_bytes())
exchange=json.loads((out/"Checks/Exchange.json").read_bytes())
assert qa["walk"]["passed"] and all(ray["passed"] for ray in qa["pilot_view"]),qa
assert all(e["triangles_below_1e-12_square_metres"]==0 and e["rigid_meshes"]==47 for e in exchange),exchange
assert all(e["material_sections"]==47 and e["materials"]==2 for e in exchange[2:]),exchange
blender("profile",src/"inspect_master.py",[args.generation],True)
if args.generation==4:
    optics=json.loads((out/"Checks/MasterProfile.json").read_bytes())["display_probes"]
    assert not any(point["blockers"] for probes in optics.values() for point in probes),optics
blender("interchange",src.parents[1]/"Explorer/Source/publish_blender.py",[out/"Interchange"],True)
blender("views",src/"compare_views.py",[args.generation],True)
