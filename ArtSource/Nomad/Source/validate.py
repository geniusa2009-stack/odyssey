"""Extract the G1 acceptance matrix from the full Unreal run and compare the two inventories."""
from pathlib import Path
import argparse, csv, json, re
from hashlib import sha256

root = Path(__file__).resolve().parents[1]
checks = root / "Checks"
parser = argparse.ArgumentParser()
parser.add_argument("report", type=Path, help="Full Automation RunTests Odyssey.Nomad report directory")
parser.add_argument("trace", type=Path, help="Drive.csv from the same run")
args = parser.parse_args()

report = json.loads((args.report / "index.json").read_bytes())
test, = (t for t in report["tests"] if t["fullTestPath"] == "Odyssey.Nomad.G1")
assert test["state"] == "Success" and not test["errors"], test["state"]
events = [e["event"] for e in test["entries"]]
messages = [e["message"] for e in events if e["message"].startswith("NM_")]
def exactly(prefix):
    row, = (m for m in messages if m.startswith(prefix))
    return row
def numbers(prefix):
    return [float(n) for n in re.findall(r"-?\d+(?:\.\d+)?", exactly(prefix))]

blender = json.loads((checks/"Assembly.json").read_text())
engine = json.loads((checks/"Unreal.json").read_text())
for metric in ("triangles", "sections"):
    assert blender[metric] == engine[metric]
    assert engine[metric] == [sum(m[metric][i] for m in engine["modules"].values()) for i in range(4)]
assert engine["android_min_lod"] == 2
assert all(v["sections"][2:] == [1,1] for v in engine["modules"].values())
assert {a[0] for a in blender["instances"]} == set(engine["modules"])
assert len(blender["parts"]) == len(list((root.parents[1]/"Content/Vehicles/Nomad/Modules").glob("SM_NM_*.uasset")))
assert all((root.parents[1]/"Content/Vehicles/Nomad/Modules"/("SM_NM_"+k+".uasset")).is_file() for k in blender["parts"])

crew = []
for i in range(1,7):
    n, hand, foot, hip, view, margin = numbers(f"NM_FIT {i:02d} ")
    assert n == i and hand <= 3 and foot <= 6 and hip <= 14 and view <= 5 and margin > 0
    exactly(f"NM_EGRESS {i:02d} ")
    crew.append(dict(crew=i, hand_error=hand, foot_error=foot, pelvis_to_seat=hip,
                     eye_to_camera=view, seated_helmet_margin=margin))
travel, top, grade, yaw, stroke, cameras = numbers("NM_DRIVE ")
distance, = numbers("NM_EXPEDITION ")
exactly("NM_BAY ")
assert travel >= 57 and top >= 5 and grade > .75 and yaw > 3 and stroke > 5 and cameras >= 6 and distance >= travel
left, right = numbers("NM_CONTACT ")
assert left > 0 and right > 0, (left, right)
with args.trace.open() as handle:
    frames = list(csv.DictReader(handle))
def names(kind):
    return {x["name"] for x in frames if x["type"] == kind}
assert names("module") == set(engine["modules"])
assert names("terrain") == {"NomadGradeUp","NomadGradeDown","NomadRock","NomadLip"}
assert len(names("pose")) > 20 and names("pose") == names("reference")
assert len(names("camera")) == 1

# The latent command exits with an error or timeout at any incomplete stage.
gates = ["Approach", "Open hatch", "Climb steps", "Walk inside", "Sit", "Possess", "Drive",
         "Brake", "Steer", "Switch views", "Traverse uneven ground", "Exit", "Short expedition"]
summary = dict(test=test["fullTestPath"], map="L_EarthCommand_Slice", platform=report["devices"][0]["platform"],
               android_device_tested=False, errors=test["errors"], warnings=test["warnings"],
               warning_sources=sorted({e["message"].split(":")[0] for e in events if e["type"] == "Warning"}),
               results={gate:"PASS" for gate in gates}, crew_fit_cm=crew, events=messages,
               trace_sha256=sha256(args.trace.read_bytes()).hexdigest(),
               blender_sha256=sha256((root/"ODYSSEY_Nomad_G1_Master.blend").read_bytes()).hexdigest())
(checks/"Drive.csv").write_bytes(args.trace.read_bytes())
(checks/"Validation.json").write_text(json.dumps(summary,indent=2)+"\n")
print(test["fullTestPath"], len(gates), "checks, 6 crew.", exactly("NM_CONTACT "), exactly("NM_EXPEDITION "))
