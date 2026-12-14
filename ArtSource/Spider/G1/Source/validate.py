"""Collect just Odyssey.Spider.G1 from the Unreal automation report and its pose capture."""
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
master = root/'ODYSSEY_Spider_G1_Master.blend'
assert geometry['sha256'] == digest(master)
assert spec['source'] == digest(project/'ArtSource/Explorer/ODYSSEY_Explorer_Master.blend')
assert geometry['contacts'] == [] and len(geometry['sightlines_m']) == 8
assert geometry['wheel_cases'] >= 76
assert len(ue['modules']) == geometry['module_count'] == len(spec['instances']) == 36
assert len(spec['parts']) == 14 and ue['android_min_lod'] == 2
assert ue['sections'] == spec['sections'] and ue['sections'][2:] == [36,36]
assert all(a > b for a,b in zip(ue['triangles'],ue['triangles'][1:]))
assert max(abs(a-b) for a,b in zip(ue['triangles'],spec['triangles'])) < 40
assert all(len(item['triangles']) == len(item['sections']) == 4 for item in ue['modules'].values())
for name in spec['parts']:
    key = 'SM_SP1_'+name
    path = project/'Content/Vehicles/Spider/G1/Modules'/(key+'.uasset')
    data = path.read_bytes()
    for lod in range(4):
        fbx = root/'Interchange'/('LOD%d'%lod)/(key+'.fbx')
        assert fbx.is_file() and fbx.stat().st_size > 1000
        assert ('../../../../../'+fbx.relative_to(project).as_posix()).encode() in data, (name,lod)
        if lod == 0:
            assert hashlib.md5(fbx.read_bytes()).hexdigest().encode() in data, name

test, = json.loads((report/'index.json').read_bytes())['tests']
assert test['fullTestPath'] == 'Odyssey.Spider.G1' and test['state'] == 'Success'
assert test['errors'] == 0
events = [entry['event'] for entry in test['entries']]
warnings = sorted(set(e['message'].split(':')[0] for e in events if e['type'] == 'Warning'))
assert set(warnings) <= {'LogHttp'}, warnings
lines = [e['message'] for e in events if e['message'].startswith('SP_')]
def collect(kind, count):
    found = [s.split() for s in lines if s.split()[0] == 'SP_'+kind]
    assert len(found) == count, (kind,len(found))
    return found

collect('SPAWN',1)
collect('OPEN',1)
seats = collect('SEAT',7)
fits = collect('FIT',19)
exits = collect('EXIT',7)
for steps in [seats,exits]:
    assert [int(row[1]) for row in steps] == [1,2,3,4,5,6,6]
assert min(float(row[2]) for row in seats) >= 2.27
crew = {}
for row in fits:
    values = dict(zip(row[4:-1:2],map(float,row[5:-1:2])))
    assert values['hand'] <= 3 and values['foot'] <= 6 and values['hip'] <= 14
    assert values['camera'] <= 5 and min(values['shoulder'],values['helmet']) > 0
    crew.setdefault(row[1],{})[('EVA_sealed','Base','Flight')[int(row[3])]]=values
assert sorted(crew)==['01','02','03','04','05','06'] and all(len(row)==3 for row in crew.values())
views = collect('CAMERAS',1)[0][1:]
assert set(views) == {'cockpit','wide','chase','orbit','wheel','cinematic'}
assert float(collect('DRIVE',1)[0][1]) >= 1.5
collect('BRAKE',2)
for row in collect('ACTIVE',2):
    assert float(row[1])>9 and float(row[-1])>=149
for row in collect('CRAWL',2):
    assert float(row[1])>44 and float(row[-1])<=1.25
for kind,height in [('STEP',78),('BRIDGE',65)]:
    assert all(int(row[1])==height for row in collect(kind,2))
for row in collect('SLOPE',2):
    assert float(row[1])>8.5 and .65<=float(row[4])<float(row[1])*.5
for row in collect('LIMITS',2):
    assert 40<=float(row[2])<float(row[3])<=135 and 0<float(row[5])<float(row[6])<68.7
    assert float(row[8])>3 and int(row[-1])>3000
for row in collect('CONTACT',2):
    assert float(row[3])<3.5 and float(row[-2])<8
assert collect('GATES',1)[0][1]=='19/19'
mission=collect('EXTREME',1)[0]
assert float(mission[1])>=55.55 and int(mission[3])==8 and lines[-1].startswith('SP_EXTREME')
assert lines.index('SP_GATES 19/19')<lines.index(lines[-1])

traces={}
for frame in ('Crawl','Step','Trench'):
    trace=report.parent/(frame+'.csv')
    rows=list(csv.DictReader(trace.open()))
    table={r['name']:r for r in rows if r['type']=='module'}
    assert len(table)==36
    assert {'RockA_A','RockB_A','RockC_A','Ledge_A','FarBank_A'}<={r['name'] for r in rows if r['type']=='terrain'}
    def point(name):return [float(table[name][k]) for k in 'xyz']
    for i in range(4):
        a,b,w,ram,rod=[point(name+str(i)) for name in ['Upper','Lower','Wheel','Barrel','Rod']]
        w[1]+=64.2 if i%2==0 else -64.2
        w[2]+=21.6
        assert abs(math.dist(a,b)-132)<.01 and abs(math.dist(b,w)-142)<.01
        assert 68.9<math.dist(ram,rod)<137.6
    if frame=='Crawl':assert point('Wheel0')[2]-point('Wheel1')[2]>40
    else:assert point('Wheel0')[0]-point('Wheel1')[0]>35
    traces[frame]=digest(trace)
    (checks/trace.name).write_bytes(trace.read_bytes())
labels=['spawn','entry','crew','drive','brake','normal_steering','4ws','crab','active_terrain',
        'auto_level','high_clearance','crawl','rock_climb','step','trench','side_slope','limb_limits','six_cameras','exit']
summary=dict(test=test['fullTestPath'],state=test['state'],errors=test['errors'],warnings=test['warnings'],
             warning_sources=warnings,results={name:'PASS' for name in labels},crew_cm=crew,cameras=views,
             extreme_run=lines[-1],android_device='NOT VERIFIED',android_min_lod=ue['android_min_lod'],
             blender_sha256=digest(master),trace_sha256=traces,events=lines)
(checks/'Validation.json').write_text(json.dumps(summary,indent=2)+'\n')
print(test['fullTestPath'],test['state'],len(labels),'checks',lines[-1])
