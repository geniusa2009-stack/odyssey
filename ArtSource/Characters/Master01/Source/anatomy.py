"""CC0 fit data to a single, metre-scale adult. Only exposed skin is exported."""
import gzip
import json
from collections import defaultdict
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "SourceData"
MORPHS = {
    "caucasian-male-young": .44, "african-male-young": .33,
    "caucasian-male-old": .14, "african-male-old": .09,
    "head-rectangular": .21, "chin-width-incr": .17, "asym-brown-1-l": .16,
    "asym-cheek-1-r": .16, "asym-mouth-1-r": .12, "mouth-laugh-lines-in": .31,
    "l-cheek-bones-incr": .22, "r-cheek-bones-incr": .19,
    "l-eye-bag-incr": .26, "r-eye-bag-incr": .2, "mouth-cupidsbow-incr": .18,
}

def obj(file):
    verts, uv, faces = [], [], defaultdict(list)
    group = "mesh"
    for row in file.read_text().splitlines():
        parts = row.split()
        if not parts:
            continue
        code, values = parts[0], parts[1:]
        if code == 'v':
            verts.append(list(map(float, values[:3])))
        elif code == 'vt':
            uv.append(tuple(map(float, values[:2])))
        elif code == 'g':
            group = values[0]
        elif code == 'f':
            face = [v.split('/') for v in values]
            faces[group].append([(int(v[0])-1, int(v[1])-1 if len(v)>1 and v[1] else 0) for v in face])
    return np.array(verts), uv, faces

def indices(faces):
    return sorted({i for face in faces for i, _ in face})

def normalize(weights):
    limited = sorted(((n,w) for n,w in weights.items() if w>.0001),key=lambda p:-p[1])[:4]
    total = sum(w for _,w in limited)
    return {n:float(w/total) for n,w in limited}

class Anatomy:
    def __init__(self):
        points, self.uv, self.faces = obj(DATA/'base.obj')
        for name, mult in MORPHS.items():
            with gzip.open(DATA/(name+'.target.gz'),'rt') as file:
                for row in file:
                    if row.strip() and row[0].isdigit():
                        i, x, y, z = row.split()
                        points[int(i)] += np.array([float(x),float(y),float(z)])*mult
        body = points[indices(self.faces['body'])]
        self.scale = 1.748 / np.ptp(body[:,1])
        self.origin = np.array([0,body[:,1].min()-.023/self.scale,0])
        self.raw = points
        self.points = self.xyz(points)
        self.weights = [{} for _ in points]
        weights = json.loads((DATA/'weights.game_engine.json').read_text())['weights']
        for name, pairs in weights.items():
            for i, w in pairs:
                self.weights[i][name] = w
        self.weights = [normalize(v) for v in self.weights]
        self.rig = json.loads((DATA/'rig.game_engine.json').read_text())
        self.joints = {name:self.points[indices(faces)].mean(axis=0) for name,faces in self.faces.items() if name.startswith('joint-')}
        self.bones = {}
        for name, info in self.rig.items():
            head, tail = self.anchor(info['head']), self.anchor(info['tail'])
            if name == 'Root':
                head, tail = np.zeros(3), np.array([0,-.11,0])
            self.bones[name]=(head, tail, info['parent'],info['roll'])
        for side in ['l','r']:
            eye=self.joints['joint-'+side+'-eye']
            self.bones['eye_'+side]=(eye,eye+[0,-.022,0],'head',0)

    def anchor(self, location):
        if 'cube_name' in location:
            return self.joints[location['cube_name']]
        return self.points[location['vertex_indices']].mean(axis=0)

    def xyz(self, points):
        return ((points-self.origin)*self.scale)[:,[0,2,1]]*[1,-1,1]

    def fit(self, name):
        """Barycentric garment projection, preserving sculpted offsets and skin weights."""
        path = DATA/name
        _, uvs, groups = obj(path.with_suffix('.obj'))
        scale = np.ones(3)
        points, weights = [], []
        in_verts = False
        for row in path.with_suffix('.mhclo').read_text().splitlines():
            fields = row.split()
            if not fields or row.startswith('#'):
                continue
            key = fields[0]
            if key in ('x_scale','y_scale','z_scale'):
                axis = 'xyz'.index(key[0])
                a, b, length = fields[1:4]
                scale[axis] = abs(self.raw[int(a),axis]-self.raw[int(b),axis])/float(length)
            if key == 'verts':
                in_verts=True
                continue
            if not in_verts:
                continue
            if not key.isdigit():
                break
            if len(fields)==1:
                points.append(self.raw[int(key)])
                weights.append(self.weights[int(key)])
                continue
            refs=list(map(int,fields[:3]))
            coeff=np.array(list(map(float,fields[3:6])))
            offset=np.array(list(map(float,fields[6:9]))) if len(fields)>=9 else np.zeros(3)
            points.append(coeff@self.raw[refs]+offset*scale)
            influence=defaultdict(float)
            for ref, factor in zip(refs,coeff):
                for bone, w in self.weights[ref].items():
                    influence[bone]+=w*factor
            weights.append(normalize(influence))
        faces = [f for group in groups.values() for f in group]
        assert len(points)>max(indices(faces)), name
        return self.xyz(np.array(points)), uvs, faces, weights

if __name__=='__main__':
    human=Anatomy()
    for name,(head,tail,parent,roll) in human.bones.items():
        if not name.endswith('_r') and not name.startswith(('thumb','ring','pinky','middle','index')):
            print(name,head.round(4),tail.round(4),parent)
    for name in ['high-poly','hair/short02/short02','eyebrows/eyebrow003/eyebrow003','eyelashes/eyelashes02/eyelashes02','clothes/shoes04/shoes04','clothes/male_casualsuit04/male_casualsuit04','teeth/teeth_base/teeth_base']:
        points,uv,faces,weights=human.fit(name)
        print(name,len(faces),points.min(0).round(3),points.max(0).round(3),sum(not w for w in weights))
    print(human.joints.get('joint-mouth'))
