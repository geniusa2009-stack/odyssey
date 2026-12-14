"""G3 parts share the G2 datum and tooling. Metres, +Y forward, +Z vertical."""
from evolve import *
import evolve as prior
from mathutils import Matrix

class Part3(Trim):
    def label(self,txt,c,r,u,size,m,*a,**kw):
        if self.lod>=2:return
        if self.name=='FlightDeck' and txt in ('PWR','PARK','REV','CRAWL','LAMP','SOS'):
            txt={'PWR':'PWR','PARK':'PARK','REV':'REV','CRAWL':'MODE','LAMP':'LAMP','SOS':'STOP'}[txt]
        if self.name=='Threshold' and 'N O M A D' in txt:return
        if self.name=='BayLid' and 'N O M A D' in txt and c[2]<2.70:return
        if self.name=='PortHatch' and 'ODYSSEY' in txt:return
        if 'SERVICE'==txt and self.name=='Coachwork':return
        if '02   /   AERIAL' in txt:return
        super().label(txt,c,r,u,size,m,*a,**kw)
    def box(self,c,size,m,*a,**kw):
        if self.name=='FlightDeck':
            if c[1]>2 and 1.6<c[2]<1.93 and size[0]>2:return
            if 2.115<c[2]<2.16 and c[1]>1.9:return
        if self.name=='Lab' and abs(c[0]-.796)<.001 and c[2]<1.8:m=P
        if self.name=='Science' and c[2]<1.2 and m==O:return
        if self.name=='BayLid' and m==W:m=G
        super().box(c,size,m,*a,**kw)

def receive(part,ob,matrix,keys):
    # Recover the original G2 surface IDs from the same 64-wide palette on mobile LODs.
    mesh=ob.data
    offset=len(part.vertices)
    part.vertices.extend(matrix@v.co-part.pivot for v in mesh.vertices)
    for face in mesh.polygons:
        name=mesh.materials[face.material_index].name
        if name=='MobileFinish':
            name=keys[int(mesh.uv_layers.active.data[face.loop_start].uv.x*16)]
        part.slots.append(name)
        part.faces.append(tuple(offset+i for i in face.vertices))
        part.smooth.append(face.use_smooth)

def shell3(p,g,lod):
    detail=lod<2
    near=lod<3
    # New short prow. The two outboard shoulders carry the load above the turning envelope.
    surface(p,[(1.13,1.19,3.202),(1.216,1.21,3.18),(1.318,1.245,3.155)],G,.068)
    surface(p,[(1.315,1.246,3.156),(1.502,1.285,3.129),(1.561,1.32,3.11)],G,.061)
    surface(p,[(1.56,1.322,3.111),(1.648,1.351,3.102),(1.72,1.419,3.074)],W,.072)
    surface(p,[(1.718,1.419,3.075),(1.775,1.576,3.046)],G,.082)
    # The structural ring rises over each wheel, then drops between the arches.
    rows=[(1.774,1.575,3.046),(2.023,1.587,2.996),(2.32,1.566,2.865),
          (2.634,1.515,2.661),(2.886,1.455,2.44),(3.017,1.393,2.259)]
    def glazing(z,w,y):
        return [(x,a,z+.059*(abs(x)/w)**3*max(0,1-(z-1.774)/.50)) for x,a,z in bow(w,y,z,lod)]
    glass=[glazing(*r) for r in rows]
    strip(g,glass,'Glass',lambda v:-.012*V((v.x,max(.08,v.y-2.02),0)).normalized())
    for line,dh in ((glass[0],-.086),(glass[-1],.076)):
        strip(p,[line,[(x,y,z+dh if dh>0 else z+dh*(1.-.4*abs(x)/1.575)) for x,y,z in line]],G,lambda v:-.069*V((v.x,max(.08,v.y-2.02),0)).normalized())
    if near:
        p.label('O D Y S S E Y',(0,3.151,1.414),-X,Z,.078,P)
        p.label('N  O  M  A  D',(0,3.191,1.233),-X,Z,.051,W)
    # Two nested sensor pods follow the hull tangent. Low lights strike the ground below the windscreen.
    for s in (-1,1):
        def lights(z,rise):
            line=[]
            for a in arc(-.25,1.19,(11,7,4,3)[lod]):
                u=(a+.25)/1.44
                x=.65+.619*sin(a)
                y=3.086-.545*(1-cos(a))
                line.append((s*x,y,z+rise*u*u))
            strip(p,[line,[(x,y,z+.022) for x,y,z in line]],L,(-s*.029,-.072,0))
        lights(1.475,.051)
        lights(1.442,.043)
        # The dark eyebrow carries a continuous optic across the outer shoulder.
        pts=[(s*x,y+.014,z) for x,y,z in bow(1.32,3.125,1.566,lod) if x>=0]
        strip(p,[pts,[(x,y,z+.048) for x,y,z in pts]],G,(-.025*s,-.043,0))
        strip(p,[[(x,y+.011,z+.013) for x,y,z in pts],[(x,y+.011,z+.029) for x,y,z in pts]],L,(-.018*s,-.039,0))
        p.box((s*.383,3.124,1.432),(.209,.099,.143),B,.031)
        for i in (0,1):
            o=X*(s*(.334+.094*i))+3.162*Y+1.432*Z
            p.rod(o,o+.034*Y,.042,T,12 if detail else 7)
            p.rod(o+.033*Y,o+.04*Y,.031,S,12 if detail else 7)
        p.box((s*.742,3.041,1.012),(.257,.182,.139),G,.029)
        p.box((s*.74,3.151,1.021),(.264,.095,.127),T,.021)
        p.box((s*.742,3.202,1.021),(.172,.024,.058),B,.012)
        if detail:p.box((s*.853,3.198,1.024),(.016,.021,.079),O,.003)
        # Sill follows the shoulder, with the two corner struts outside the forward field.
        corners=[line[-1 if s>0 else 0] for line in glass]
        aft=[(x,.165,z) for x,y,z in corners]
        strip(g,[[a,b] for a,b in zip(aft,corners)],'Glass',(-s*.012,0,0))
        contour(p,corners,.049,.061,G)
        contour(p,aft,.072,.081,G)
        if detail:contour(p,[(x+s*.028,y,z) for x,y,z in corners],.011,.011,T)
        p.box((s*1.146,1.374,1.392),(.11,2.422,.786),P,.026)
        p.box((s*1.343,1.256,1.797),(.502,2.19,.054),W,.019)
        p.box((s*1.542,1.244,1.831),(.106,2.166,.041),G,.009)
        p.box((s*1.372,.172,1.952),(.234,.10,1.971),G,.02)
        p.box((s*1.144,-1.882,1.382),(.102,1.773,.788),D,.024)
        side(p,s,[(.143,.96),(.916,.96),(1.12,1.421),(1.271,1.802),(.148,1.802)],1.113,1.556,W)
        side(p,s,[(.198,1.069),(.862,1.069),(1.069,1.51),(1.031,1.66),(.198,1.66)],1.541,1.571,G)
        side(p,s,[(.217,1.114),(.832,1.114),(.981,1.477),(.971,1.618),(.217,1.618)],1.561,1.598,P)
        # Detachable power port with captive isolation tab.
        p.rod((s*1.591,.718,1.393),(s*1.628,.718,1.393),.126,G,20 if detail else 10)
        p.rod((s*1.626,.718,1.393),(s*1.645,.718,1.393),.095,T,18 if detail else 10)
        p.box((s*1.657,.728,1.397),(.039,.114,.034),O,.004)
        if detail:p.label('DC   /   ISO',(s*1.602,.704,1.176),s*Y,Z,.038,G)
        # Aft cheek is a single replaceable rejection panel above a graphite dust boot.
        side(p,s,[(-2.804,1.779),(-1.045,1.779),(-1.045,3.082),(-2.113,3.165),(-2.807,2.951)],1.179,1.515,W)
        p.box((s*1.318,-1.124,1.41),(.419,.164,.932),W,.043)
        dark=[(-2.737,1.884),(-1.13,1.884),(-1.13,3.049),(-2.18,3.084),(-2.736,2.91)]
        side(p,s,dark,1.503,1.552,G)
        face=[(-2.688,2.002),(-1.888,2.002),(-1.222,2.921),(-2.207,2.976),(-2.687,2.837)]
        side(p,s,face,1.535,1.58,D)
        for i in range(12 if detail else 6 if near else 3):
            t=i/(12 if detail else 6 if near else 3)
            p.beam((s*1.594,-2.607+.751*t,2.071),(s*1.594,-2.058+.754*t,2.878),.022 if detail else .037,.026,T,X)
        side(p,s,[(-1.783,1.95),(-1.169,1.95),(-1.169,2.797)],1.54,1.59,P)
        if near:p.label('03',(s*1.599,-1.405,2.172),s*Y,Z,.208,G)
        if detail:
            for y,z in ((-2.63,1.946),(-1.212,1.996),(-1.21,2.691)):
                p.rod((s*1.57,y,z),(s*1.606,y,z),.012,T,8)
        # The side optical ports live below the weather rail, one at each end.
        p.box((s*1.423,-.08,3.047),(.17,3.734,.087),G,.022)
        for y in (.52,-1.72):
            p.box((s*1.505,y,3.086),(.124,.478,.106),G,.029)
            p.rod((s*1.549,y,3.086),(s*1.59,y,3.079),.046,S,12)
            if near:p.box((s*1.571,y+.128,3.087),(.013,.108,.027),L,.006)
        p.box((s*1.484,PORT,3.106),(.202,1.335,.15),W,.038)
        p.box((s*1.583,PORT,3.134),(.051,.742,.036),L,.008)
        p.box((s*1.388,1.11,3.076),(.149,1.091,.091),G,.019)
    # A single roof spine contains the phased array, forward rangefinder and two flashers.
    lid(p,[(3.001,1.449,2.321,-2.812),(3.085,1.526,2.225,-2.834),(3.142,1.536,2.135,-2.825)],G)
    lid(p,[(3.126,1.535,2.145,-2.825),(3.211,1.458,1.878,-2.733),(3.255,1.163,1.547,-2.431)],W)
    lid(p,[(3.226,.825,1.763,-2.087),(3.291,.748,1.578,-1.97)],G)
    lid(p,[(3.286,.742,1.557,-1.969),(3.326,.612,1.416,-1.923)],P)
    p.box((0,1.596,3.255),(.924,.179,.125),G,.04)
    p.box((0,1.687,3.257),(.793,.039,.078),S,.015)
    for s in (-1,1):
        p.box((s*1.072,-.347,3.261),(.256,3.244,.032),D,.011)
        if detail:
            for i in range(16):p.box((s*1.072,-1.803+.194*i,3.282),(.223,.032,.014),T,.005)
        p.box((s*1.036,-2.113,3.246),(.165,.318,.071),G,.026)
        p.box((s*1.036,-2.113,3.295),(.108,.254,.028),A,.007)
        if near:p.box((s*.645,1.663,3.2),(.275,.073,.033),L,.007)

def shields(p,lod):
    hero=lod<2
    seg=(24,16,11,8)[lod]
    for s in (-1,1):
        for f in (-1,1):
            c=Y*(AXLE*f)+Z*R
            def band(x,r,start=23,end=183):
                # The upper fender carries a flattened reaction rib. Keep jounce clearance at the lip.
                return [c+s*x*X+Y*(f*r*cos(a*DEG))+Z*min(1.073,r*sin(a*DEG)) for a in arc(start,end,seg)]
            def inward(v):return -.04*V((0,v.y-f*AXLE,v.z-R)).normalized()
            strip(p,[band(1.109,1.026),band(1.708,1.047),band(2.145,1.007)],G,inward)
            strip(p,[band(2.145,1.006),band(2.162,.975),band(2.117,.938)],B,inward)
            strip(p,[band(1.469,1.157,27,174),band(1.991,1.189,27,174),band(2.12,1.104,27,174),band(2.135,1.009,27,174)],W,
                  lambda v:-.069*V((0,v.y-f*AXLE,v.z-R)).normalized())
            if hero:
                strip(p,[band(2.137,1.068,49,134),band(2.142,1.033,49,134)],T,(-s*.026,0,0))
                for a in (44,79,102,156):
                    v=band(2.112,1.047,a,a)[0]
                    p.rod(v,v+.031*s*X,.013,T,8)
            # The work lamp is recessed into a shoe bolted to the forward end of the guard.
            o=c+s*1.764*X+.943*f*Y+.423*Z
            base=(X,.917*Y+.398*f*Z,.917*Z-.398*f*Y)
            p.box(o,(.802,.168,.24),G,.039,base)
            p.box(o+.089*f*Y+.034*Z+s*.107*X,(.466,.028,.049),L if f==1 else A,.009,base)
            p.box(o+.056*f*Y+.121*Z+s*.309*X,(.056,.047,.173),L if f==1 else A,.012,base)
            for i in range(2 if hero else 1):
                a=o+X*s*(-.275+.105*i)+.02*Z
                p.rod(a,a+f*.107*Y,.052,T,10)
                p.rod(a+f*.106*Y,a+f*.112*Y,.037,L,10)
            p.box(c+s*1.829*X-f*.974*Y,(.56,.06,.38),B,.013)
            if hero:
                p.box(c+s*2.106*X-f*.978*Y,(.049,.078,.338),G,.013)
                p.box(c+s*2.135*X-f*.979*Y+.127*Z,(.017,.056,.075),O,.006)

def wheel3(w,a,d,lod):
    hero=lod<2
    n=(56,36,20,12)[lod]
    q=(32,24,16,10)[lod]
    # The offset inner shoulder keeps the G2 steering axis. A split metal web takes radial load.
    shell=[(-.139,.606),(-.14,.712),(-.09,.75),(.209,.75),(.272,.704),(.251,.609)]
    if hero:shell=[(-.137,.603),(-.143,.677),(-.116,.729),(-.09,.75),(.198,.75),(.265,.727),(.277,.698),(.252,.605)]
    w.lathe((0,0,0),X,shell,B,n,True)
    w.lathe((0,0,0),X,[(-.119,.339),(-.127,.429),(.18,.441),(.233,.409),(.235,.328)],G,n,True)
    w.lathe((0,0,0),X,[(-.199,.158),(-.072,.322),(.137,.359),(.225,.276),(.266,.19)],T,n)
    ring(w,.238*X,X,.338,.423,.038,P,n)
    ring(w,.269*X,X,.152,.192,.031,O,n)
    w.rod(.228*X,.287*X,.151,G,n)
    w.rod(.28*X,.312*X,.091,T,n//2)
    if hero:
        ring(w,.247*X,X,.606,.637,.043,T,n)
        ring(w,.281*X,X,.66,.674,.015,G,n)
        w.label('N M',(.314,0,0),Y,Z,.058,P)
    if not hero:w.lathe((0,0,0),X,[(-.097,.408),(-.104,.641),(.132,.649),(.161,.418)],B,n,True)
    for k in range(q):
        u=cos(2*pi*k/q)*Y+sin(2*pi*k/q)*Z
        t=X.cross(u)
        # Alternating skids and paired leaf springs with sealed bead anchors.
        for s in (-1,1) if hero else (1,):
            ang=(.388*s if hero else .17*(-1)**k)
            w.box(u*.766+X*(.061+(.102*s if hero else 0)),(.223 if hero else .398,(.079,.113,.144,.205)[lod],.048),G,.009,
                   (X*cos(ang)+t*sin(ang),t*cos(ang)-X*sin(ang),u))
        if hero:
            w.box(u*.7+X*.263,(.064,.102,.105),G,.01,(X,t,u))
            for side in (-1,1):
                inner=.402*u+X*.208+t*.017*side
                elbow=.518*u+X*.228+t*.075*side
                outer=.624*u+X*.218+t*.02*side
                for v,b in [(inner,elbow),(elbow,outer)]:w.beam(v,b,.022,.027,T,X)
            if lod==0:
                w.beam(.407*u-X*.062-t*.015,.615*u-X*.074+t*.044,.03,.032,G,X)
        elif lod==2:
            w.beam(.41*u+X*.196-t*.051,.626*u+X*.207+t*.075,.054,.057,T,X)
    for k in range(6):
        u=cos(k*pi/3)*Y+sin(k*pi/3)*Z
        t=X.cross(u)
        pts=[.167*u-.068*t,.335*u-.099*t,.377*u+.048*t,.204*u+.093*t]
        w.prism([.204*X+v for v in pts],[.254*X+v for v in pts],P)
        if hero:
            w.box(u*.295+X*.257,(.018,.089,.043),G,.005,(X,u,t))
            w.rod(u*.118+X*.275,u*.118+X*.299,.016,T,8)
            w.rod(u*.387+X*.241,u*.387+X*.273,.013,G,8)
    for z in (-.116,.116):
        for s in (-1,1):
            a.beam((0,s*.249,z),(.551,s*.054,z),.10,.096,G)
            if hero:a.rod((.002,s*.208,z),(.002,s*.331,z),.059,T,10)
    a.rod((.52,0,-.173),(.52,0,.172),.077,T,10)
    a.rod((.404,0,0),(.754,0,0),.104,G,10)
    a.prism([(.093,-.286,z) for z in (-.18,-.13)]+[(.093,.286,z) for z in (-.13,-.18)],
            [(.558,-.13,z) for z in (-.146,-.098)]+[(.558,.13,z) for z in (-.098,-.146)],T)
    d.rod(X*0,X*.50,.046,T,10 if hero else 7)
    d.rod(X*.021,X*.334,.082,G,14 if hero else 7)
    if hero:
        d.rod(X*.33,X*.435,.076,G,14)
        for i in range(6):d.rod(X*(.235+.031*i),X*(.257+.031*i),.091,G,12)
        d.rod(X*.17,X*.199,.086,T,14)

def flight(p,displays,keys,lod):
    # Bend the two off-axis displays around their local centres, retaining Explorer switch geometry.
    hero=lod<2
    p.box((0,2.442,1.558),(2.247,.814,.299),G,.049)
    p.box((0,2.126,1.738),(2.203,.261,.148),T,.025)
    p.box((0,2.518,1.759),(2.235,.789,.087),D,.018)
    p.box((0,2.105,1.811),(2.101,.227,.107),G,.019)
    # Wrap the upper instrument rail around the outside shoulder. Matt trim absorbs reflections.
    for s in (-1,1):
        p.box((s*1.366,1.641,1.862),(.49,1.535,.078),G,.031)
        p.box((s*1.306,1.391,1.909),(.317,.791,.038),D,.014)
        p.box((s*1.217,1.717,1.94),(.036,.594,.041),T,.012)
        p.box((s*1.26,1.44,1.949),(.045,.26,.034),B,.009)
        p.beam((s*1.069,1.659,1.793),(s*1.033,2.094,2.03),.054,.067,G)
        p.box((s*.728,1.838,1.789),(.628,.034,.014),T,.005)
        if hero:
            for x in (-.17,0,.17):
                p.box((s*.762+x,1.917,1.792),(.149,.083,.009),D,.003)
            for i in range(4):
                p.box((s*1.306,1.535+.052*i,1.934),(.086,.036,.014),B,.003)
    p.box((-.077,2.043,1.78),(1.126,.136,.079),G,.015)
    up=V((0,.39,.921)).normalized()
    for k,(name,x,y,z,theta) in enumerate([
        ('NavigationDisplay',-.756,2.056,1.907,0),
        ('SystemsDisplay',-.157,1.997,1.926,-17),
        ('PassengerDisplay',.745,2.058,1.908,4)]):
        ob=displays[name]
        rot=Matrix.Rotation(theta*DEG,4,'Z')
        c=V((x,y,z))
        axis=rot.to_3x3()
        right=axis@X; u=axis@up; toward=right.cross(u)
        basis=(right,-toward,u)
        # These are the saved G2 objects, in world metres, including Explorer's original pivot.
        origin=V(((-.76,0,.76)[k],2.02,1.931))
        receive(p,ob,Matrix.Translation(c)@rot@Matrix.Translation(-origin)@ob.matrix_world,keys)
        p.box(c-toward*.074,(.564,.119,.348),G,.025,basis)
        p.box(c+u*.165,(.578,.17,.023),B,.009,basis)
        p.box(c+u*.168+toward*.087,(.532,.009,.008),T,.002,basis)
        if not hero:continue
        o=c+toward*.062
        def xy(a,b):return o+right*a+u*b
        if k==1:
            for j,txt in enumerate(('PWR','CAB','LNK','AUX')):
                p.label(txt,xy(.145,.04-.026*j),right,u,.015,L)
            continue
        # Topographic lines are a route reference. Runtime mode and power values stay on the HUD.
        for i in range(6 if not lod else 4):
            line=[]
            for j in range(18):
                t=j/17
                line.append(xy(-.196+.398*t,-.108+i*.028+.012*sin(10*t+.52*i)+.014*cos(16*t-i*.33)))
            for v,w in zip(line,line[1:]):p.rod(v,w,.0011,T,4)
        for j,letter in enumerate(('N','E','S','W')):
            p.label(letter,xy(.092*sin(j*pi/2),.087*cos(j*pi/2)),right,u,.014,L)
        path=[xy(a,b)+toward*.0015 for a,b in [(-.163,-.053),(-.078,-.076),(-.043,-.021),(.019,.033),(.08,.011),(.13,.057)]]
        contour(p,path,.004,.002,O)
        for v in path[::2]:p.rod(v,v+.0017*toward,.0056,A,8)
        p.label('TRAVERSE' if k==0 else 'SURVEY',xy(.143,.093),right,u,.014,C)
    # Centred mission tile between the inboard monitors.
    o=V((.302,2.037,1.916))
    n=X.cross(up)
    p.box(o,(.308,.12,.346),G,.017,(X,-n,up))
    p.box(o+n*.063,(.262,.014,.28),S,.009,(X,-n,up))
    if hero:
        o+=n*.072
        p.label('WHEEL   /   TRAVEL',o+.106*up,X,up,.02,W)
        for s in (-1,1):
            for t in (-1,1):
                c=o+s*.081*X+(.047*t-.02)*up
                p.box(c,(.022,.003,.047),C,0,(X,-n,up))
                p.box(c-s*.031*X,(.036,.003,.005),L,0,(X,-n,up))
        p.box(o-up*.02,(.077,.003,.139),T,0,(X,-n,up))
    # The six stock glove keys retain their interaction centres. Provide protected auxiliary keys.
    for x in (-1.034,-.92,-.478,-.361):
        p.box((x,1.795,1.716),(.014,.116,.066),T,.004)
    p.box((-.42,1.772,1.68),(.118,.094,.011),O,.003)
    for xc,labels in ((-.175,('COM','MAN','4WS')),(.663,('BAY','DOCK','CAB'))):
        p.box((xc,1.912,1.72),(.333,.168,.137),G,.013)
        for j,name in enumerate(labels):
            x=xc+.098*(j-1)
            p.box((x,1.81,1.707),(.07,.055,.044),P if j!=1 else T,.006)
            if hero:
                p.box((x,1.779,1.705),(.024,.013,.008),C,.002)
                p.label(name,(x,1.823,1.751),X,Z,.021,W)
    for s in (-1,1):
        p.box((s*1.102,1.706,1.817),(.163,.873,.093),D,.021)
        p.box((s*1.106,1.739,1.87),(.11,.578,.019),B,.008)
        p.box((s*.733,1.021,1.037),(.606,.591,.059),T,.012)
        p.box((s*.733,.739,1.067),(.287,.058,.018),L,.004)
        if hero:
            for k in range(9):p.box((s*1.106,1.66+k*.028,1.887),(.082,.009,.011),T,.002)
        # Rider's hands and feet use the G2 transforms.
        x=.76+s*.315
        p.rod((x,1.266,1.735),(x,1.58,1.735),.033,B,12)
        for y in (1.29,1.56):p.rod((x,y,1.655),(x,y,1.741),.024,T,10)

def service(body,hatch,lab,dock,lidpart,pod,pad,lod):
    prior.entry(body,hatch,lod)
    prior.workspace(lab,lod)
    prior.equipment(dock,lidpart,lod)
    hero=lod<2
    for s in (-1,1):
        hatch.box((-1.582,PORT+s*.548,2.043),(.026,.021,1.892),B,.007)
        hatch.box((-1.59,PORT+s*.452,1.399),(.036,.037,.431),G,.006)
        body.box((s*1.546,PORT,.667),(.112,1.253,.113),D,.023)
        body.box((s*1.051,-.091,.536),(.177,4.265,.153),G,.035)
        lab.box((s*.621,-1.248,2.917),(.054,1.974,.158),G,.018)
        lab.box((s*.587,-1.245,2.884),(.024,1.898,.029),L,.007)
        lab.box((s*.776,.812,1.973),(.39,.061,.087),T,.013)
        lab.box((s*.776,.772,1.978),(.266,.033,.052),G,.011)
        if hero:lab.box((s*.776,.751,1.98),(.086,.01,.012),O,.002)
        lab.box((s*.76,.799,1.547),(.396,.077,.106),T,.015)
        lab.box((s*.768,.743,1.551),(.261,.056,.042),B,.012)
        # Standardised captive locks tie the science cassette to the fixed uprights.
        pod.box((s*.984,-3.248,1.565),(.122,.082,1.271),T,.018)
        pod.box((s*.986,-3.296,1.561),(.087,.039,.582),G,.012)
        for z in (1.141,2.002):
            pod.rod((s*.984,-3.27,z),(s*.984,-3.317,z),.073,G,12)
            pod.rod((s*.984,-3.314,z),(s*.984,-3.326,z),.048,O,10)
            pod.box((s*.984,-3.336,z),(.016,.018,.061),T,.004)
        pod.box((s*.488,-3.275,1.236),(.704,.027,.115),G,.013)
        if hero:
            pod.box((s*.424,-3.294,1.238),(.294,.017,.013),T,.004)
            pod.box((s*.773,-3.296,1.238),(.031,.019,.039),C,.007)
        # Survey bay edge seal, paired guide marks and flush contacts on the extending platform.
        lidpart.box((s*.963,-3.306,2.705),(.035,.043,.524),B,.006)
        lidpart.box((s*.654,-3.311,2.676),(.208,.045,.046),L,.008)
        dock.rod((s*.678,-3.173,2.29),(s*.678,-3.242,2.288),.052,T,14)
        dock.rod((s*.678,-3.242,2.288),(s*.678,-3.257,2.288),.038,S,12)
        dock.box((s*.887,-3.18,2.965),(.172,.071,.027),L,.008)
        pad.box((s*.256,-2.94,2.459),(.048,.382,.006),T,.002)
        if hero:
            for f in (-1,1):
                pad.box((s*.466,-2.94+f*.208,2.459),(.166,.019,.006),L,.001)
                pad.box((s*.54,-2.94+f*.155,2.459),(.019,.126,.006),L,.001)
    body.box((1.608,PORT,1.459),(.025,.601,.171),G,.017)
    if hero:
        for i,z in enumerate((1.084,1.459)):
            for y in (-1.526,-.872,-.218):
                lab.box((.762,y,z),(.047,.563,.042),T,.008)
                lab.box((.734,y-.191,z),(.017,.107,.047),O if i else G,.007)
        # The filters and the medical rack share a recessed handle rail.
        lab.box((-.783,-1.953,1.971),(.049,.086,1.404),T,.019)
        lab.box((-.741,-1.951,1.944),(.042,.078,1.193),B,.016)
        hatch.label('O D Y S S E Y    /    0 3',(-1.588,PORT,1.45),-Y,Z,.041,G)
        body.label('POWER    /    03',(1.622,PORT,1.46),Y,Z,.062,W)
        lidpart.label('N O M A D',(0,-3.313,2.734),X,Z,.143,P)
        lidpart.label('D R O N E    /    03',(0,-3.313,2.557),X,Z,.046,W)
        dock.label('D O C K',(0,-3.243,2.331),X,Z,.037,L)
        lab.box((1.173,-.549,2.034),(.177,.932,.084),G,.014)
        for j,label in enumerate(('ASSAY','CORE','DRONE')):
            lab.label(label,(1.081,-.255-.284*j,2.044),-Y,Z,.027,W)
        for s in (-1,1):lab.label('DRIVE' if s<0 else 'MISSION',(s*.768,.751,1.582),X,Z,.026,G)

keep=('HatchPane',)
static_displays=('NavigationDisplay','PassengerDisplay','SystemsDisplay')
def design(lod,hardware,keys):
    parts={}
    def new(name,grp,pivot=(0,0,0)):
        if name in ('HatchPane','Survey','Array') or name.startswith('Tread'):return Retain(pivot,lod)
        parts[name]=Part3(name,grp,lod,pivot)
        return parts[name]
    p=new('Coachwork','BODY')
    receive(p,hardware['Keel'],hardware['Keel'].matrix_world,keys)
    shell3(p,new('Panorama','GLASS'),lod)
    shields(p,lod)
    wheel3(new('Wheel','WHEELS'),new('Wishbone','SUSPENSION'),new('Strut','SUSPENSION'),lod)
    stock.access(new,lod)
    combine(p,parts.pop('Threshold'))
    for i in range(4):
        key='Tread'+str(i)
        ob=hardware[key]
        piece=Part3(key,'AIRLOCK',lod,(-1.71-.305*i,PORT,.8-.2*i))
        parts[key]=piece
        receive(piece,ob,Matrix.Translation(piece.pivot),keys)
    stock.deck(new,lod)
    stock.payload(new,lod)
    flight(parts['FlightDeck'],hardware,keys,lod)
    combine(parts['Dock'],parts.pop('DroneBay'))
    service(p,parts['PortHatch'],parts['Lab'],parts['Dock'],parts['BayLid'],parts['Science'],parts['Tray'],lod)
    return parts
