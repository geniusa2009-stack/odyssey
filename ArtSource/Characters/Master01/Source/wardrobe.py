"""Tailoring, closure bands and mission equipment built directly on the weighted garment cage."""
from math import sin, cos, pi, exp
import numpy as np
from mathutils import Vector,Matrix
from anatomy import indices
from assembly import Part

def garment(human,part,mode):
    eva=mode=='EVA'
    field=mode=='Field'
    shell='Field' if field else 'Shell'
    points=human.points.copy()
    groups=human.faces['helper-tights']
    normals=np.zeros_like(points)
    for f in groups:
        a,b,c=[points[i] for i,t in f[:3]]
        for i,t in f:
            normals[i]+=np.cross(b-a,c-a)
    for i in indices(groups):
        x,y,z=points[i]
        n=normals[i]/max(np.linalg.norm(normals[i]),.00001)
        bulk=.029 if eva else (.016 if field else .011)
        cuff=max(0,min(1,(abs(x)-.36)/.125))
        flex=min(1,exp(-((z-.535)/.086)**2)+exp(-((z-1.037)/.078)**2)+cuff)
        fold=(sin(159*z+19*x+23*y)+.55*sin(102*z+27*y-42*x))*(.0016+.0028*flex)
        points[i]+=n*(bulk*(1-.46*cuff)+fold)
    def zone(face):
        x,y,z=points[[i for i,t in face]].mean(0)
        x=abs(x)
        if x>.215 or z>1.09:
            return shell
        if 1.02<z<1.105:
            return 'Webbing'
        if z<.30:
            return 'Flex'
        if .465<z<.602:
            return 'Stone' if not field else 'Webbing'
        if x>.242:
            return 'Tape'
        return 'Webbing' if field else shell
    faces=[]
    for f in groups:
        x,y,z=human.points[[i for i,t in f]].mean(0)
        if z<.163 or z>1.523 or (abs(x)>.455 and y<-.186):
            continue
        faces.append(f)
    part.surface(points,human.uv,faces,human.weights,zone)
    extra=.018 if eva else 0
    # Raised, open neck seal with a folded knit inner gaiter.
    levels=[1.457,1.49,1.499,1.509,1.518,1.536,1.539]
    part.tube([(0,-.016,z) for z in levels],[(a+extra,a+.016+extra) for a in (.124,.102,.099,.099,.091,.085,.079)],
              'neck_01',['Flex','Webbing','Steel' if eva else 'Tape','Ink','Flex','Webbing'],40,close=False)
    # Waist tensioner and the front pressure zip follow the torso profile.
    part.tube([(0,-.018,z) for z in (1.013,1.02,1.056,1.066)],
              [(.179+extra,.143+extra),(.186+extra,.154+extra),(.183+extra,.157+extra),(.178+extra,.146+extra)],
              'pelvis',['Ink','Webbing','Ink'],40,close=False)
    front=[(0,-d-extra,z) for d,z in ((.166,1.046),(.16,1.117),(.162,1.18),(.161,1.259),(.167,1.321),(.154,1.366),(.131,1.422),(.117,1.486))]
    bind=['pelvis','spine_01','spine_02']+['spine_03']*4+['neck_01']
    part.tube(front,(.013,.005),bind,'Webbing',8)
    part.tube([(x,y-.005,z) for x,y,z in front],.0028,bind,'Steel',6)
    part.panel((0,-.171-extra,1.04),(.079,.022,.052),'pelvis','Steel',.009)
    part.panel((0,-.184-extra,1.04),(.057,.009,.032),'pelvis','Ink')
    part.panel((0,-.19-extra,1.04),(.025,.006,.012),'pelvis','Signal',.003)
    for sign,side in ((-1,'r'),(1,'l')):
        leg='thigh_'+side
        # Soft webbing routed over the shoulder. Webbing ends in metal ladder locks.
        route=[(.084,-.148,1.062),(.108,-.143,1.174),(.122,-.148,1.294),(.134,-.138,1.393),
               (.142,-.097,1.473),(.139,-.02,1.517),(.131,.055,1.488),(.122,.097,1.389),(.094,.108,1.278),(.074,.102,1.055)]
        anchors=['pelvis','spine_02']+['spine_03']*7+['pelvis']
        path=[(sign*x,y+(extra if y>0 else -extra),z+extra*.48) for x,y,z in route]
        part.tube(path,(.023,.006),anchors,'Webbing',10)
        for seam in (-.016,.016):
            part.tube([(x+seam,y+(.006 if y>0 else -.006),z+.003) for x,y,z in path],.0012,anchors,'Tape',5)
        for z,y in ((1.177,-.142),(1.392,-.136)):
            x=sign*(.108 if z<1.3 else .135)
            part.panel((x,y-extra,z),(.056,.026,.04),'spine_03' if z>1.3 else 'spine_02','Steel')
            part.panel((x,y-.012-extra,z),(.039,.005,.019),'spine_03' if z>1.3 else 'spine_02','Ink',.003)
        # Card pocket, knee reinforcement, stacked welt on utility boots.
        part.panel((sign*.152,-.114-extra,.735),(.112,.052,.162),leg,'Stone' if not field else 'Field',.019)
        part.panel((sign*.152,-.145-extra,.787),(.114,.013,.046),leg,'Webbing',.009)
        part.panel((sign*.152,-.153-extra,.776),(.036,.006,.011),leg,'Signal',.003)
        for j in range(3):
            part.panel((sign*.155,-.101-extra,.509+j*.029),(.099,.019,.022),'calf_'+side if j<1 else leg,'Tape',.009)
        for j in range(2):
            p=Vector(human.bones['lowerarm_'+side][0])
            u=(Vector(human.bones['hand_'+side][0])-p).normalized()
            loc=Vector(human.bones['hand_'+side][0])-u*(.024+.125*j)
            dims=[.049,.054,.053,.051,.05] if not j else [.061,.064,.064,.062,.06]
            part.tube([loc+u*t for t in (-.029,-.022,-.015,.011,.024)],[r+extra*.68 for r in dims],
                'lowerarm_'+side,['Flex','Signal' if not j else 'Stone','Webbing','Ink'],20)
        # Articulated bellows sit around the elbow, clear of the wrist disconnect.
        elbow=Vector(human.bones['lowerarm_'+side][0])
        axis=(Vector(human.bones['hand_'+side][0])-elbow).normalized()
        for j in range(4):
            mid=elbow+axis*(.027+j*.019)
            r=.067+.002*j+extra*.65
            part.tube([mid+axis*u for u in (-.009,-.005,.005,.009)],[r-.002,r,r,r-.002],
                      'lowerarm_'+side,['Ink','Webbing','Ink'],20,close=False)
        # Badge on the upper arm sits on a textile carrier.
        arm='upperarm_'+side
        rot=Matrix.Rotation(sign*.68,3,'Y')
        part.panel((sign*.265,-.09-extra,1.364),(.082,.011,.085),arm,'Ink',.014,rot)
        for j in range(3):
            p=Vector((sign*.265,-.099-extra,1.366))+rot@Vector((0,0,.015*(j-1)))
            part.panel(p,(.042 if j!=1 else .058,.003,.008),arm,['Stone','Ivory','Signal'][j],.003,rot)
    # Replaceable chest electronics and a recessed latch.
    part.panel((.061,-.17-extra,1.306),(.099,.03,.083),'spine_03','Webbing',.013)
    part.panel((.061,-.188-extra,1.306),(.084,.009,.068),'spine_03','Ink',.007)
    part.panel((.061,-.194-extra,1.319),(.058,.005,.012),'spine_03','Tab',.003)
    for k in range(3):
        part.panel((.04+.021*k,-.194-extra,1.292),(.014,.006,.01),'spine_03','Signal' if k==2 else 'Steel',.003)
    part.panel((-.063,-.168-extra,1.336),(.094,.016,.032),'spine_03','Ink')
    lettering(part,(-.064,-.177-extra,1.335))
    if field or eva:
        packdepth=.164 if eva else .088
        back=.1+extra+packdepth*.5
        part.panel((0,back,1.284),(.338,packdepth,.422 if eva else .309),'spine_03','Flex',.045)
        part.panel((0,back+packdepth*.48,1.29),(.319,.053,.38 if eva else .28),'spine_03',shell,.036)
        for z in (1.209,1.369):
            part.panel((0,back+packdepth*.5+.026,z),(.32,.018,.03),'spine_03','Webbing')
        if eva:
            for sign in (-1,1):
                route=[(sign*x,y,z) for x,y,z in ((.128,.242,1.18),(.181,.14,1.149),(.202,.03,1.146),(.195,-.093,1.173),(.139,-.151,1.21))]
                part.tube(route,.018,'spine_03','Flex',14,ref=(0,0,1))
                part.tube([(sign*.14,-.125,1.212),(sign*.14,-.177,1.212),(sign*.14,-.185,1.212)],
                          [.031,.029,.021],'spine_03',['Steel','Signal'],20)

def lettering(part,origin):
    # Stitched five-row stencil, grouped in the garment draw.
    glyphs={'O':[7,5,5,5,7],'D':[6,5,5,5,6],'Y':[5,5,2,2,2],
            'S':[7,4,7,1,7],'E':[7,4,7,4,7]}
    for j,ch in enumerate("ODYSSEY"):
        for row,mask in enumerate(glyphs[ch]):
            for col in range(3):
                if mask&(4>>col):
                    x,y,z=origin
                    x+=.00268*(j*4+col-13)
                    z+=.00268*(2-row)
                    s=.00131
                    part.polygon([part.point((x+dx,y,z+dz),'spine_03') for dx,dz in [(-s,-s),(s,-s),(s,s),(-s,s)]],'Ivory',flat=True)

def outfit(human,mode):
    part=Part(mode)
    base=mode=='Base'
    if base:
        points,uv,faces,w=human.fit('clothes/male_casualsuit04/male_casualsuit04')
        def casual(face):
            p=points[[i for i,t in face]].mean(0)
            return 'Undershirt' if p[2]>1.038 else 'Webbing'
        part.surface(points,uv,faces,w,casual)
    else:
        garment(human,part,mode)
    # Exposed arm skin ends inside the shirt. Flight gloves retain all finger weights.
    points=human.points.copy()
    faces=[]
    for f in human.faces['body']:
        x,y,z=points[[i for i,t in f]].mean(0)
        if (abs(x)>(.215 if base else .431) and z>.89) or (base and z>1.338 and z<1.496 and abs(x)<.163):
            faces.append(f)
    if base:
        part.surface(points,human.uv,faces,human.weights,'Skin')
    else:
        def color(f):
            x,y,z=points[[i for i,t in f]].mean(0)
            return 'Tape' if y>-.293 and z>1.063 else 'Glove'
        part.surface(points,human.uv,faces,human.weights,color)
    shoes,uv,faces,w=human.fit('clothes/shoes04/shoes04')
    shoes[:,2]-=.0195
    for sign,side in ((-1,'r'),(1,'l')):
        def bootline(z):
            return (sign*(.196-.105*(z-.095)),-.011,z)
        axis=[bootline(z) for z in (.058,.089,.143,.193,.222,.23,.24)]
        if base:
            continue
        part.tube(axis,[(.059,.072),(.064,.077),(.063,.062),(.061,.06),(.065,.061),(.065,.062),(.059,.058)],
                  ['foot_'+side]*2+['calf_'+side]*5,['Ink','Glove','Flex','Webbing','Signal' if mode=='EVA' else 'Tape','Ink'],24)
        part.panel((sign*.19,-.075,.157),(.069,.013,.051),'calf_'+side,'Webbing',.01)
        for j in range(2):
            part.panel((sign*.19,-.083,.144+j*.025),(.074,.009,.009),'calf_'+side,'Steel',.003)
    if not base:
        for sign,side in ((-1,'r'),(1,'l')):
            for z in (.022,.059):
                part.tube([(sign*.197,-.078,z+d) for d in (-.018,-.01,.003,.009)],
                          [(.063,.143),(.067,.146),(.066,.145),(.061,.142)],'foot_'+side,
                          ['Ink','Glove' if z<.04 else 'Webbing','Ink'],32)
            for i in range(3):
                part.panel((sign*.197,-.105-i*.016,.093-i*.008),(.091,.016,.012),'foot_'+side,'Tape',.005)
    part.surface(shoes,uv,[f for f in faces if min(shoes[i,2] for i,t in f)<(.112 if base else .154)],w,'Boots')
    return part
