"""Separate local-view head and close-fitting flight helmet. Shape deltas in metres."""
from math import exp,sin,cos,pi
from assembly import Part

def features(human):
    face=Part('Head')
    scalp=Part('Hair')
    body=human.points
    headfaces=[f for f in human.faces['body'] if min(body[i,2] for i,t in f)>1.436 and
               max(abs(body[i,0]) for i,t in f)<.125]
    skin=face.surface(body,human.uv,headfaces,human.weights,'Skin')
    for name in ['Blink_L','Blink_R','JawOpen','Smile','Concern','Rounded']:
        face.shapes[name]={}
    def blink(idx,p):
        x,y,z=p
        if y>-.119 or abs(z-1.66)>.016:
            return
        side='L' if x>0 else 'R'
        a=(abs(x)-.030)/.016
        if abs(a)>1.28:
            return
        dz=z-(1.659+.0012*a)
        factor=max(0,min(1,1.15-a*a*.81))*max(0,min(1,(.015-abs(dz))/.008))
        if factor>0:
            face.shapes['Blink_'+side][idx]=(0,-.00195*factor,(-.0016-dz)*factor)
    for i,idx in skin.items():
        x,y,z=body[i]
        blink(idx,(x,y,z))
        if y>-.085:
            continue
        cheek=exp(-((abs(x)-.026)/.016)**2-((z-1.592)/.021)**2)
        brow=exp(-((abs(x)-.021)/.025)**2-((z-1.683)/.014)**2)
        mouth=exp(-(x/.027)**2-((z-1.593)/.017)**2)
        opening=max(0,min(1,(1.593-z)/.004))*max(0,min(1,(.058-abs(x))/.035))
        if opening>.001:
            face.shapes['JawOpen'][idx]=(0,.003*opening,-.014*opening)
        if cheek>.003:
            face.shapes['Smile'][idx]=(x*.13*cheek,.002*cheek,.0056*cheek)
        if mouth>.003:
            face.shapes['Rounded'][idx]=(-x*.23*mouth,-.004*mouth,0)
        if brow+cheek>.003:
            face.shapes['Concern'][idx]=(0,0,.004*brow-.003*cheek)
    for name,material in [('high-poly','Eyes'),('eyebrows/eyebrow003/eyebrow003','Brows'),
                         ('eyelashes/eyelashes02/eyelashes02','Lashes'),('hair/short02/short02','Hair')]:
        points,uv,faces,weights=human.fit(name)
        if material=='Eyes':
            # The original high-poly eye uses a transparent corneal cap on its own UV island.
            clear=[f for f in faces if all(uv[t][0]>.85 and uv[t][1]<.148 for i,t in f)]
            faces=[f for f in faces if f not in clear]
            weights=[{'eye_l' if x>0 else 'eye_r':1} for x,y,z in points]
            face.surface(points,uv,clear,weights,'Wetline')
        else:
            if material=='Brows':
                points[:,2]=1.675+(points[:,2]-1.674)*.78-.0024*(abs(points[:,0])/.054)**2
                points[:,1]-=.0009
            if material=='Lashes':
                points[:,2]=1.661+(points[:,2]-1.661)*.87
            weights='head'
        part=scalp if material=='Hair' else face
        mapping=part.surface(points,uv,faces,weights,material)
        for i,j in mapping.items():
            x,y,z=points[i]
            if material=='Lashes':
                blink(j,points[i])
            elif material=='Brows':
                face.shapes['Concern'][j]=(0,0,.004*exp(-((abs(x)-.021)/.023)**2))
    # An inset dental arch, trimmed behind the molars. The lower arch follows the jaw.
    points,uv,faces,weights=human.fit('teeth/teeth_base/teeth_base')
    dental=[f for f in faces if min(points[i,1] for i,t in f)<-.126]
    mapping=face.surface(points,uv,dental,'head','Teeth')
    for i,j in mapping.items():
        if points[i,2]<1.591:
            face.shapes['JawOpen'][j]=(0,.003,-.014)
    for side in [-1,1]:
        line=[]
        for k in range(13):
            a=k/6-1
            line.append((side*(.030+.012*a),-.144+.005*a*a+.002*a,1.6554+.0034*a*a+.0008*a))
        face.tube(line,.00041,'head','Wetline',6,ref=(0,0,1))
    return face,scalp

def helmet():
    shell=Part('Helmet')
    visor=Part('Visor')
    def xyz(a,b,delta=0):
        return ((.127+delta)*cos(b)*sin(a),-.055-(.158+delta)*cos(b)*cos(a),1.666+(.157+delta)*sin(b))
    # Shell and visor share an exact aperture perimeter. Rubber surround follows the lip.
    for panel in (shell,visor):
        mapping={}
        for j in range(-10,12):
            for i in range(-24,24):
                window=-9<=i<9 and -5<=j<5
                if window!=(panel is visor):
                    continue
                quad=[]
                for x,y in ((i,j),(i+1,j),(i+1,j+1),(i,j+1)):
                    key=(x%48,y)
                    if key not in mapping:
                        mapping[key]=panel.point(xyz(x*pi/24,y*pi/24),'head')
                    quad.append(mapping[key])
                color='Visor' if window else 'Flex' if (abs(i+.5)<10 and abs(j+.5)<6) or j< -7 else 'Shell'
                panel.polygon(quad,color)
    for side in (-1,1):
        for a,b in [(9,5),(9.45,5.45)]:
            color='Ink' if a==9 else 'Steel'
            shell.tube([xyz(k*pi/24,side*b*pi/24,.001) for k in range(-9,10)],.003,'head',color,8,ref=(0,0,1))
            shell.tube([xyz(side*a*pi/24,k*pi/24,.001) for k in range(-5,6)],.003,'head',color,8)
        shell.tube([(side*r,-.044,1.654) for r in (.116,.13,.14,.145,.148,.151)],
                   [.053,.058,.054,.05,.042,.04],'head',['Flex','Steel','Flex','Shell','Stone'],32,ref=(0,1,0))
        for k in range(3):
            shell.panel((side*.151,-.043,1.644+.009*k),(.003,.037,.003),'head','Ink',.001)
        shell.panel((side*.114,-.112,1.61),(.018,.036,.018),'head','Signal',.005)
    shell.tube([(0,-.033,z) for z in (1.489,1.501,1.514,1.521,1.53,1.54,1.546)],
               [(.134,.135),(.136,.139),(.131,.136),(.13,.136),(.124,.132),(.124,.13),(.115,.128)],
               'neck_01',['Flex','Steel','Signal','Flex','Steel','Ink'],40,close=False)
    shell.panel((0,-.176,1.566),(.089,.024,.027),'head','Flex')
    shell.panel((0,-.19,1.567),(.046,.002,.004),'head','Tab',.001)
    return shell,visor
