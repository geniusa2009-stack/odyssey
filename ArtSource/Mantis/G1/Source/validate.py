"""Collect just Odyssey.Mantis.G1 from the Unreal automation report and its pose capture."""
import csv, hashlib, json, math, sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
project = root.parents[2]
checks = root/'Checks'
report = Path(sys.argv[1]).resolve()
def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def read(name):
    return json.loads((checks/name).read_bytes())

spec, geometry, ue = map(read, ['Assembly.json', 'Geometry.json', 'Unreal.json'])
master = root/'ODYSSEY_Mantis_G1_Master.blend'
assert geometry['sha256'] == digest(master)
assert spec['source'] == digest(project/'ArtSource/Explorer/ODYSSEY_Explorer_Master.blend')
assert geometry['contacts'] == [] and len(geometry['sightlines_m']) == 6
assert geometry['wheel_cases'] == 80 and geometry['rotor_slide_cases'] == 24
assert len(ue['modules']) == geometry['module_count'] == len(spec['instances']) == 35
assert len(spec['parts']) == 14 and ue['android_min_lod'] == 2
assert ue['sections'] == spec['sections'] and ue['sections'][2:] == [35,35]
assert all(a > b for a,b in zip(ue['triangles'],ue['triangles'][1:]))
assert max(abs(a-b) for a,b in zip(ue['triangles'],spec['triangles'])) < 40
assert all(len(item['triangles']) == len(item['sections']) == 4 for item in ue['modules'].values())
for name in spec['parts']:
    key = 'SM_MT1_'+name
    path = project/'Content/Vehicles/Mantis/G1/Modules'/(key+'.uasset')
    data = path.read_bytes()
    for lod in range(4):
        fbx = root/'Interchange'/('LOD%d'%lod)/(key+'.fbx')
        assert fbx.is_file() and fbx.stat().st_size > 1000
        assert ('../../../../../'+fbx.relative_to(project).as_posix()).encode() in data, (name,lod)
        if lod == 0:
            assert hashlib.md5(fbx.read_bytes()).hexdigest().encode() in data, name

test, = json.loads((report/'index.json').read_bytes())['tests']
assert test['fullTestPath'] == 'Odyssey.Mantis.G1' and test['state'] == 'Success'
assert test['errors'] == 0
events = [entry['event'] for entry in test['entries']]
warnings = sorted(set(e['message'].split(':')[0] for e in events if e['type'] == 'Warning'))
assert set(warnings) <= {'LogHttp'}, warnings
lines = [e['message'] for e in events if e['message'].startswith('MT_')]
def collect(kind, count):
    found = [s.split() for s in lines if s.split()[0] == 'MT_'+kind]
    assert len(found) == count, (kind,len(found))
    return found

collect('SPAWN',1)
collect('OPEN',1)
seats = collect('SEAT',7)
fits = collect('FIT',7)
exits = collect('EXIT',7)
for steps in [seats,fits,exits]:
    assert [int(row[1]) for row in steps] == [1,2,3,4,5,6,6]
assert min(float(row[2]) for row in seats) >= 2.27
crew = {}
for row in fits[:6]:
    values = dict(zip(row[2:-1:2],map(float,row[3:-1:2])))
    assert values['hand'] <= 3 and values['foot'] <= 6 and values['hip'] <= 14
    assert values['camera'] <= 5 and min(values['shoulder'],values['helmet']) > 0
    crew[row[1]] = values
views = collect('CAMERAS',1)[0][1:]
assert set(views) == {'cockpit','wide','chase','orbit','wheel','cinematic'}
drive, short_drive = collect('DRIVE',2)
assert float(drive[4]) > 4 and float(drive[7]) >= 2 and float(drive[10]) >= 2
assert all(float(d[13]) <= .09 for d in (drive,short_drive))
assert all(float(d[1]) >= 1.8 for d in collect('HOVER',2))
assert float(collect('TAKEOFF',1)[0][1]) >= 7.4
flight, hop = collect('FLIGHT',2)
assert float(flight[1]) > 18 and float(flight[4]) >= 8.3 and float(hop[1]) >= 6
assert all(0 <= float(d[1]) <= 1.5 for d in collect('LAND',2))
collect('STOW',2)
trip = collect('SCOUT',1)[0]
assert lines[-1].startswith('MT_SCOUT') and float(trip[2]) >= 12 and float(trip[5]) >= 6
trace = report.parent/'Drive.csv'
with trace.open() as f:
    rows = list(csv.DictReader(f))
mods = {r['name']:r for r in rows if r['type']=='module'}
assert set(mods) == set(ue['modules'])
assert all(math.isfinite(float(v)) for row in rows for v in list(row.values())[2:])
assert sum(r['type']=='pose' for r in rows) == 55
assert sum(r['type']=='camera' and float(r['name'])==49 for r in rows) == 1
for i in range(4):
    for part in ('Duct','Impeller'):
        assert abs(abs(float(mods[part+str(i)]['y'])) - 260.2) < .02

labels = ['spawn','canopy','walk_in','crew_fit','possession','drive','brake','steering',
          'suspension','hover','vtol','short_flight','landing','ground_return','cameras','exit']
summary = dict(test=test['fullTestPath'],state=test['state'],errors=test['errors'],
               warnings=test['warnings'],warning_sources=warnings,
               results={name:'PASS' for name in labels},crew_EVA_cm=crew,cameras=views,
               scout_run=lines[-1],android_device='NOT VERIFIED',android_min_lod=ue['android_min_lod'],
               blender_sha256=digest(master),trace_sha256=digest(trace),events=lines)
(checks/'Drive.csv').write_bytes(trace.read_bytes())
(checks/'Validation.json').write_text(json.dumps(summary,indent=2)+'\n')
print(test['fullTestPath'],test['state'],len(labels),'checks',lines[-1])
