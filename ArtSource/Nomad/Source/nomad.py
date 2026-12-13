"""NOMAD G1. Blender metres. X starboard, Y forward, Z up. Cabin deck at 1.00 m."""
import math,sys
from math import sin,cos,pi,atan2,sqrt
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
EX=ROOT.parent/'Explorer'
sys.path.insert(0,str(EX/'Source'))
from meshkit import Part,Vector as V,X,Y,Z,DEG
W='Ceramic'; P='Pearl'; G='Graphite'; B='Rubber'; T='Titanium'; D='Deck'
L='TaskLight'; C='Cyan'; O='Orange'; A='Amber'; H='Thermal'; S='Screen'
WHEEL=1.73
AXLE=2.10
R=.79
DECK=1.0
SEAT=1.24
PORT=-.43
# Pressed strips. Terminate the wall at the frame on both sides of each aperture.
def strip(p,lines,mat,offset,loop=False):
    m,n=len(lines),len(lines[0])
    a=[V(v) for line in lines for v in line]
    b=[v+(offset(v) if callable(offset) else V(offset)) for v in a]
    count=m*n
    faces=[]
    for j in range(m-1):
        for i in range(n if loop else n-1):
            u=j*n+i;v=j*n+(i+1)%n
            face=(u,v,v+n,u+n)
            faces.extend([face,tuple(i+count for i in reversed(face))])
    for k in (0,(m-1)*n):
        for i in range(n if loop else n-1):
            u=k+i;v=k+(i+1)%n
            faces.append((u,v,v+count,u+count))
    if not loop:
        for k in (0,n-1):
            for j in range(m-1):
                u=k+j*n
                faces.append((u,u+n,u+n+count,u+count))
    p.solid(a+b,faces,mat)

def arc(a,b,n):return [a+(b-a)*i/n for i in range(n+1)]
def bow(width,nose,z,lod):
    # Tangent corner rails transition to a slightly crowned central windscreen.
    r=.49*width
    q=(10,7,4,3)[lod]
    a=[(width-r+r*cos(i),nose-r+.88*r*sin(i),z) for i in arc(0,pi/2,q)]
    half=a+[(x*(width-r),nose-.12*r*x*x,z) for x in arc(1,0,q)[1:]]
    return [(-x,y,z) for x,y,z in half[-2::-1]]+list(reversed(half))
def surface(p,stations,mat,depth=.042,sl=0):
    lines=[bow(w,y,z,p.lod) for z,w,y in stations]
    if sl:lines=[line[sl:-sl] for line in lines]
    strip(p,lines,mat,lambda v:-V((v.x*.90,max(.05,v.y-2.02),0)).normalized()*depth)

def plan(w,f,a,z,lod):
    q=(9,6,4,2)[lod]
    r=w*.29
    return bow(w,f,z,lod)+[(w-r+r*cos(t),a+r+r*sin(t),z) for t in arc(0,-pi/2,q)]+[(-w+r+r*cos(t),a+r+r*sin(t),z) for t in arc(-pi/2,-pi,q)]
def lid(p,profiles,mat):
    lines=[plan(w,f,a,z,p.lod) for z,w,f,a in profiles]
    n=len(lines[0])
    faces=[tuple(range(n)),tuple(range(n*(len(lines)-1),n*len(lines)))]
    for j in range(len(lines)-1):
        for k in range(n):
            i=j*n+k;v=j*n+(k+1)%n
            faces.append((i,v,v+n,i+n))
    p.solid([v for line in lines for v in line],faces,mat)

def build(lod):
    parts={}
    def new(name,group,pivot=(0,0,0)):
        p=Part(name,group,lod,pivot)
        parts[name]=p
        return p
    hero=lod<2; near=lod<3
    shell=new('Monocoque','BODY')
    glass=new('Panorama','GLASS')
    base=new('Keel','CHASSIS')
    trim=new('Frames','CABIN')
    lights=new('Optics','LIGHTING')
    roof=new('Crown','BODY')
    # Shallow underfloor battery cassette protected between the two crossmembers.
    lid(base,[(.365,.96,2.67,-2.79),(.435,1.085,2.85,-2.93),(.74,1.115,2.91,-3),(.91,1.16,2.95,-3.05)],G)
    lid(base,[(.795,1.135,2.9,-2.80),(.93,1.20,3.00,-2.89),(.999,1.21,3.03,-2.89)],D)
    base.box((0,-.42,.87),(3.12,1.29,.26),G,.07)
    base.box((0,-.42,.978),(3.14,1.20,.044),D,.012)
    for s in (-1,1):
        base.box((s*1.09,0,.64),(.096,5.10,.20),T,.038)
        base.box((s*1.39,-.425,.542),(.28,1.31,.19),H,.04)
        if near:
            base.box((s*1.544,-.42,.675),(.032,1.19,.034),O,.009)
            for k in range(3):base.box((s*.48,-1.15+k*1.1,.368),(.90,1.075,.055),D,.021)
    # Lower crash beam, sensor chin, wrapped cowl and belt rail.
    nose=[(.74,1.09,2.91),(.93,1.18,3.04),(1.265,1.18,3.17),(1.61,1.205,3.236),
          (1.785,1.415,3.20),(1.88,1.56,3.125)]
    surface(shell,nose[:3],G,.085)
    surface(shell,[nose[2],(1.367,1.19,3.194),(1.396,1.187,3.204)],T)
    surface(shell,[(1.396,1.187,3.204),(1.524,1.19,3.234)],G,.078)
    surface(shell,[(1.525,1.19,3.231),nose[3],nose[4],nose[5]],W,.073)
    surface(trim,[nose[-1],(1.96,1.57,3.085)],G,.083)
    surface(trim,[(1.96,1.57,3.085),(1.983,1.57,3.073)],B,.032)
    glazing=[(1.982,1.57,3.073),(2.33,1.556,2.955),(2.68,1.51,2.799),(3.034,1.43,2.56)]
    surface(glass,glazing,'Glass',.014)
    surface(trim,[glazing[-1],(3.122,1.419,2.491)],G,.079)
    for s in (-1,1):
        for (z,w,y),(zz,ww,yy) in zip(glazing,glazing[1:]):
            trim.beam((s*w,y-.49*w,z),(s*ww,yy-.49*ww,zz),.067,.083,G)
        shell.box((s*1.179,1.32,1.362),(.066,2.37,.744),P,.036)
        shell.box((s*1.12,-1.937,1.40),(.12,1.87,.81),G,.043)
        # Structural sills bridge the axles. Keep the volume under the arch open.
        for lo,hi in ((.155,2.42),(-2.63,-1.015)):
            q=(lo+hi)/2
            shell.box((s*1.381,q,1.825),(.363,hi-lo,.181),W,.038)
            trim.box((s*1.51,q,1.94),(.117,hi-lo,.08),G,.022)
        for start,end in ((.17,1.02),(-1.068,-1.016)):
            shell.box((s*1.334,(start+end)/2,1.38),(.445,end-start,.77),W,.058)
        # Raked side panes, between the door header and forward corner.
        for rows,mat in ((glazing,'Glass'),([(3.034,1.43,2.56),(3.122,1.419,2.491)],G)):
            strip(glass if mat=='Glass' else trim,[[(s*w,.23,z),(s*w,y-.49*w,z)] for z,w,y in rows],mat,(-s*(.014 if mat=='Glass' else .071),0,0))
        trim.box((s*1.467,.212,2.427),(.137,.127,1.15),G,.02)
        for a,b in zip(glazing,glazing[1:]):
            trim.beam((s*a[1],.232,a[0]),(s*b[1],.232,b[0]),.076,.091,G)
        trim.box((s*1.42,.185,1.45),(.20,.12,.92),G,.021)
        if near:
            for k in range(4):
                shell.box((s*1.564,.385+k*.092,1.45),(.021,.041,.27),G,.01,(X,.91*Y-.415*Z,.415*Y+.91*Z))
            shell.box((s*1.559,.612,1.69),(.012,.63,.034),O,.007)
        # Rear shear wall and the two replaceable air treatment panels.
        shell.box((s*1.385,-1.10,2.057),(.323,.166,2.105),W,.041)
        shell.box((s*1.372,-2.53,2.419),(.25,.28,1.227),W,.05)
        shell.box((s*1.424,-1.843,2.019),(.244,1.376,.242),W,.038)
        trim.box((s*1.458,-1.837,2.486),(.075,1.30,.718),G,.026)
        # The service panel is opaque, with independent intake and exhaust louvres.
        shell.box((s*1.517,-1.84,2.49),(.056,1.21,.617),P,.028)
        shell.box((s*1.424,-1.855,2.947),(.196,1.375,.315),W,.048)
        if near:
            for y in (-2.27,-1.41):
                for k in range(6):
                    shell.box((s*1.554,y,2.362+k*.058),(.04,.226,.036),G,.008)
            if hero:shell.label('E C S',(s*1.55,-1.84,2.51),s*Y,Z,.097,G)
        # Front marker optics follow the actual fascia.
        for lo,hi in ((.40,.77),(.802,1.015)):
            def line(z):return [v for v in bow(1.204,3.249,z,lod) if lo-.052<=s*v[0]<=hi+.06]
            if len(line(1.44))>=2:strip(lights,[line(1.442),line(1.492)],L,(0,-.05,0))
        base.rod((s*.755,3.025,.954),(s*.755,3.136,.954),.095,G,14)
        base.rod((s*.755,3.128,.954),(s*.755,3.149,.954),.052,O,12)
    base.box((0,3.053,1.094),(1.165,.162,.205),B,.058)
    if near:
        for k in range(3):base.box((0,3.133,1.04+.052*k),(.95,.025,.02),D,.004)
        shell.label('O D Y S S E Y',(0,3.252,1.462),-X,Z,.083,W)
        shell.label('N O M A D',(0,3.242,1.682),-X,Z,.104,G)
    # A recessed rail separates the demister duct from the optical mask.
    surface(trim,[(1.798,1.439,3.199),(1.817,1.47,3.181)],D,.018)
    for s in (-1,1):
        trim.beam((s*1.413,1.871,3.069),(s*1.433,.184,3.074),.117,.081,G)
        shell.box((s*1.471,1.006,3.145),(.033,1.478,.046),P,.01)
        trim.beam((s*1.081,2.901,1.94),(s*.997,2.419,3.066),.051,.072,G)
        trim.box((s*1.402,-.413,3.061),(.174,4.384,.084),G,.015)
        trim.box((s*1.208,1.368,1.732),(.078,2.36,.107),G,.02)
        trim.box((s*1.309,-1.848,3.041),(.255,1.466,.064),P,.017)
        if near:
            for k in range(3):
                shell.box((s*.978,2.982+.032*k,1.137),(.058,.031,.116),P,.006,(X*.873-Y*.488*s,X*.488*s+Y*.873,Z))
    # A continuous upper spine and replaceable roof pressure panel.
    lid(roof,[(3.058,1.455,2.546,-2.705),(3.133,1.492,2.493,-2.735),(3.235,1.43,2.374,-2.701),
              (3.301,1.273,2.166,-2.577),(3.34,1.021,1.915,-2.381)],W)
    lid(roof,[(3.32,1.115,1.71,-2.02),(3.356,1.108,1.695,-2.01)],G)
    for s in (-1,1):
        roof.box((s*1.214,-.09,3.309),(.064,3.806,.054),T,.018)
        lights.box((s*1.49,-.50,3.143),(.027,.692,.034),L,.009)
    if near:
        for k in range(6):roof.box((0,-1.644+k*.526,3.368),(1.944,.488,.022),H,.014)
    access(new,lod)
    running(new,lod)
    deck(new,lod)
    payload(new,lod)
    return parts
def access(new,lod):
    door=new('PortHatch','DOORS',(-1.588,PORT,3.071))
    pane=new('HatchPane','GLASS',door.pivot)
    frame=new('Threshold','AIRLOCK')
    for s in (-1,1):
        leaf=door if s<0 else frame
        glazing=pane if s<0 else frame
        leaf.box((s*1.505,PORT,1.459),(.154,1.118,.894),W,.049)
        leaf.box((s*1.484,PORT,2.927),(.157,1.12,.269),W,.041)
        for a in (-1,1):
            leaf.box((s*1.497,PORT+a*.505,2.339),(.153,.108,.99),G,.023)
            frame.box((s*1.499,PORT+a*.579,2.023),(.148,.043,2.055),B,.012)
        leaf.box((s*1.497,PORT,1.937),(.15,1.006,.086),G,.019)
        leaf.box((s*1.49,PORT,2.778),(.156,1.005,.11),G,.021)
        if s<0:
            glazing.box((s*1.54,PORT,2.348),(.017,.923,.785),'Glass',.006)
        else:
            leaf.box((s*1.497,PORT,2.35),(.118,.932,.81),W,.033)
            leaf.box((s*1.567,PORT,2.34),(.044,.879,.733),P,.024)
        leaf.box((s*1.59,PORT,1.203),(.028,1.074,.082),G,.013)
        if lod<3:
            leaf.label('N O M A D',(s*1.586,PORT,1.59),s*Y,Z,.149,G)
            if lod<2:leaf.label('O D Y S S E Y    /    E X P E D I T I O N     0 1',(s*1.586,PORT,1.434),s*Y,Z,.036,G)
            for k in range(3):leaf.box((s*1.61,PORT+s*(.24+.08*k),1.202),(.012,.045,.072),O,.004,(X,.91*Y-.415*Z,.415*Y+.91*Z))
    frame.rod((-1.588,PORT-.58,3.071),(-1.588,PORT+.58,3.071),.049,T,14)
    for sign in (-1,1):
        y=PORT+sign*.405
        door.rod((-1.588,y-.091,3.071),(-1.588,y+.091,3.071),.068,G,12)
        door.beam((-1.4,y,1.584),(-1.4,y,1.84),.051,.045,T)
        for z in (1.59,1.831):door.box((-1.439,y,z),(.112,.06,.042),T,.009)
    for x in (-1.629,-1.192):
        frame.box((x,.32,1.611),(.141,.185,.36),G,.033)
        frame.box((x-.075,.32,1.658),(.015,.146,.176),S,.009)
        frame.box((x-.082,.32,1.514),(.024,.09,.054),C,.005)
        if lod<2:frame.label('OPEN',(x-.087,.32,1.651),-Y,Z,.039,W)
    # Four nested tread carriers pull out of the transverse sill.
    for i in range(4):
        p=new('Tread%d'%i,'AIRLOCK',(-1.71-.305*i,PORT,.8-.20*i))
        pivot=p.pivot
        p.box(pivot-Z*.039,(.315,.986-i*.04,.078),D,.018)
        p.box(pivot-X*.15-Z*.021,(.019,.90-i*.04,.036),O,.004)
        for s in (-1,1):
            edge=pivot+Y*s*(.463-.02*i)-.07*Z
            p.beam(edge-.063*X,edge+.238*X+.184*Z,.062,.075,T)
            if lod<2:
                p.rod(edge-Y*.042,edge+Y*.042,.035,G,10)
                for j in range(3):p.box(pivot+X*(j-.9)*.068+Y*s*.216,(.022,.347,.006),B,0)
    # Pressure ring between the entry and the flight deck.
    frame.box((0,.177,3.01),(2.986,.122,.14),G,.028)
    for s in (-1,1):
        frame.box((s*1.41,.177,2.014),(.108,.113,2.037),T,.032)
        frame.box((s*1.367,.109,2.18),(.047,.04,.43),L,.009)

def running(new,lod):
    # Single radial mesh reused at four corners. Layered sprung bands and replaceable chevrons.
    p=new('Wheel','WHEELS')
    fac=(56,36,24,16)[lod]
    n=(32,24,16,10)[lod]
    p.lathe((0,0,0),X,[(-.242,.436),(-.274,.57),(-.267,.689),(-.207,.754),(.207,.754),(.267,.689),(.274,.57),(.242,.436)],B,fac,True)
    p.lathe((0,0,0),X,[(-.225,.355),(-.241,.414),(-.212,.467),(.229,.467),(.268,.437),(.273,.366),(.241,.348)],T,fac,True)
    p.lathe((0,0,0),X,[(-.225,.371),(.156,.368),(.196,.323),(.21,.243),(.245,.204)],G,fac)
    p.lathe((0,0,0),X,[(.204,.203),(.267,.206),(.293,.165),(.297,.133)],T,n)
    p.lathe((0,0,0),X,[(.292,.137),(.309,.133),(.316,.107)],G,n)
    if lod<3:
        for r,t,mat in ((.45,.247,G),(.488,.266,D),(.666,.276,H),(.694,.271,T),(.175,.293,O)):
            p.lathe((0,0,0),X,[(t-.018,r-.009),(t,r-.01),(t+.005,r+.009),(t-.023,r+.01)],mat,fac,True)
    for i in range(n):
        angle=i*2*pi/n
        U=cos(angle)*Y+sin(angle)*Z
        F=X.cross(U)
        if lod<3:
            for s in (-1,1):
                # Grooved drive shoes on the wire carcass. Clock left and right edges.
                a=.28*s
                p.box(U*.766+s*X*.119,(.249,.076 if lod<2 else .106,.047),H if i%2 else G,.01,
                    (X*cos(a)+F*sin(a),F*cos(a)-X*sin(a),U))
                if lod==0:p.box(U*.789+s*X*.122,(.206,.026,.006),D,0,(X*cos(a)+F*sin(a),F*cos(a)-X*sin(a),U))
        else:p.box(U*.764,(.41,.13,.05),G,0,(X,F,U))
        if lod<2:
            for sign in (-1,1):
                p.beam(X*.271+.495*U-F*.029*sign,X*.275+.658*U+F*.035*sign,.023,.012,D if sign==1 else H,X)
            p.box(.26*X+U*.702,(.058,.07,.072),H,.01,(X,F,U))
    for i in range(8 if lod<3 else 4):
        U=cos(i*pi*2/(8 if lod<3 else 4))*Y+sin(i*pi*2/(8 if lod<3 else 4))*Z
        F=X.cross(U)
        p.beam(X*.227+U*.191,X*.222+U*.36+F*.057,.076,.059,P,X)
        if lod<2:
            p.rod(X*.276+U*.408,X*.288+U*.408,.017,G,8)
            p.rod(X*.298+U*.15,X*.311+U*.15,.012,G,8)
    if lod<2:p.label('O D Y',(.32,0,0),Y,Z,.061,W)
    # Floating fenders follow the shoulder and clear jounce under steering.
    p=new('Mudguards','BODY')
    for s in (-1,1):
        for f in (-1,1):
            center=X*1.65*s+Y*AXLE*f+Z*R
            def curve(x,r,lo=-11,hi=191):
                if f>0:lo=max(lo,23 if lo<0 else 28)
                else:hi=min(hi,157 if hi>180 else 152)
                return [center+s*x*X+(Y*cos(a*DEG)+Z*sin(a*DEG))*r for a in arc(lo,hi,(30,20,14,10)[lod])]
            strip(p,[curve(-.51,.965),curve(.393,.965),curve(.455,.941),curve(.47,.912)],G,lambda v:-.062*V((0,v.y-f*AXLE,v.z-R)).normalized())
            strip(p,[curve(.462,.929,7,173),curve(.479,.98,7,173),curve(.399,1.022,7,173),curve(-.291,1.022,7,173)],W,
                  lambda v:-.045*V((0,v.y-f*AXLE,v.z-R)).normalized())
            strip(p,[curve(.483,.967,73,107),curve(.483,.941,73,107)],P,(-s*.012,0,0))
            for k in (-1,1):
                if k==f:
                    pt=center+Y*.868*f+Z*.446
                    p.box(pt,(.858,.071,.178),G,.018,(X,Y*.89+Z*.456*f,Z*.89-Y*.456*f))
                    p.box(pt+Y*.043*f+X*.236*s,(.253,.045,.045),L if f>0 else A,.011)
                    p.box(pt+Y*.036*f-X*.165*s,(.30,.038,.045),G,.011)
                    continue
                p.box(center+Y*.94*k+X*.38*s+Z*.09,(.141,.095,.282),G,.022)
                p.box(center+Y*.949*k+X*.453*s+Z*.145,(.01,.051,.102),A if f==k else O,.004)
                if lod<2:
                    for a in (26,53):
                        pt=center+X*.457*s+(.986*cos(a*DEG)*k)*Y+.986*sin(a*DEG)*Z
                        p.rod(pt-X*s*.027,pt+X*s*.015,.012,T,8)
            if lod<2 and f==1:
                p.box(center-Y*.919-Z*.12,(.58,.057,.339),B,.014)
    # Pivot about Y. The strut follows the moving upright via a separate pivot.
    arm=new('Wishbone','SUSPENSION')
    for k in (-1,1):
        for z in (-.109,.109):
            arm.beam((.02,k*.262,z),(.548,k*.041,z),.096,.085,T)
            arm.rod((0,k*.20,z),(0,k*.32,z),.069,G,12)
        arm.rod((.55,k*.049,-.204),(.55,k*.049,.169),.057,G,12)
    arm.rod((.421,0,0),(.73,0,0),.092,H,16)
    damper=new('Strut','SUSPENSION')
    damper.rod((0,0,0),(.5,0,0),.039,T,12)
    damper.rod((0,0,0),(.324,0,0),.064,G,16)
    damper.rod((.265,0,0),(.314,0,0),.069,O,14)
    if lod<2:
        for k in range(5):damper.rod((.04*k+.037,0,0),(.04*k+.055,0,0),.072,H,14)

def deck(new,lod):
    p=new('FlightDeck','INTERIOR')
    p.box((0,-.048,.989),(2.235,5.51,.036),D,.011)
    # Shared seat pedestals and sticks use the Explorer occupied volume unchanged.
    p.box((0,2.168,1.811),(2.284,.372,.22),G,.052)
    p.box((0,2.17,1.692),(2.18,.314,.076),P,.024)
    p.box((0,2.54,1.619),(2.232,.624,.367),G,.039)
    for s in (-1,1):
        p.box((s*.998,2.205,1.331),(.114,.222,.633),T,.02)
        p.box((s*.758,1.775,1.049),(.394,.348,.076),G,.029)
        for j in (-1,1):
            p.box((s*.758+j*.105,1.797,1.106),(.166,.218,.029),B,.014,(X,.985*Y+.174*Z,.985*Z-.174*Y))
        for x in (.405,1.113):
            p.box((s*x,1.337,1.643),(.154,.57,.167),G,.028)
            p.beam((s*x,1.18,1.28),(s*x,1.46,1.64),.068,.074,T)
        p.box((s*.54,1.176,3.048),(.225,1.68,.079),G,.019)
        p.box((s*.54,1.176,3.004),(.033,1.323,.016),L,.006)
        p.box((s*.48,-1.21,3.021),(.104,1.884,.073),L,.014)
        p.beam((s*1.288,.39,2.962),(s*1.314,1.65,2.941),.042,.043,T)
        if lod<3:
            for x in (.12,.964):
                p.box((s*x,.10,1.013),(.028,4.413,.009),P,0)
            for i in range(10):p.box((s*.44,-2.31+i*.433,1.011),(.59,.009,.005),G,0)
    if lod<3:
        p.box((-.699,1.898,1.726),(.71,.144,.129),D,.018)
        for i,label in enumerate(('PWR','PARK','REV','CRAWL','LAMP','SOS')):
            x=-.974+.111*i
            p.box((x,1.813,1.711),(.062,.053,.042),O if i in (1,5) else B,.008)
            if lod<2:
                p.box((x,1.779,1.712),(.023,.013,.009),A if i==5 else C,.004)
                p.label(label,(x,1.819,1.755),X,Z,.023,W)
        for j in range(2):
            p.box((-.76,1.977,2.127+j*.016),(.579,.09,.017),G,.005)
    p=new('Lab','INTERIOR')
    # Workbench on starboard, clear cross-aisle opposite the folding steps.
    p.box((1.106,-.88,1.428),(.592,2.005,.856),D,.034)
    p.box((1.091,-.88,1.892),(.654,2.062,.066),P,.02)
    for i in range(3):
        y=-1.556+.68*i
        for j in range(2):
            p.box((.796,y,1.235+.407*j),(.055,.652,.378),W,.014)
            p.box((.76,y,1.35+.407*j),(.038,.207,.041),G,.011)
        if lod<2:p.label(('CORE','ASSAY','E C S')[i],(.763,y,1.61),-Y,Z,.046,G)
    p.box((1.319,-.54,2.367),(.15,.942,.568),G,.031)
    p.box((1.237,-.54,2.367),(.023,.805,.465),S,.014)
    if lod<3:
        p.label('EXPEDITION   /   01',(1.222,-.479,2.528),-Y,Z,.048,W)
        for i in range(5):
            p.box((1.222,-.366,2.41-.049*i),(.01,.33-.025*i,.011),C,0)
            p.box((1.222,-.71,2.41-.049*i),(.01,.123,.011),O if i==2 else P,0)
    p.box((0,-2.378,1.442),(2.274,.604,.816),G,.048)
    p.box((0,-2.385,1.88),(2.31,.598,.077),T,.027)
    for k in range(3):
        x=(k-1)*.723
        p.box((x,-2.315,1.436),(.686,.539,.684),P,.057)
        p.box((x,-2.031,1.539),(.313,.045,.08),G,.013)
        if lod<3:
            p.label('N  0%d'%(1+k),(x,-2.037,1.271),X,Z,.078,G)
            for j in (-1,1):p.box((x+.268*j,-2.028,1.426),(.046,.049,.574),O,.01)
    p.box((-1.007,-1.632,1.88),(.298,.87,1.724),G,.045)
    for z,label in ((1.474,'EVA'),(2.27,'MED')):
        p.box((-.841,-1.632,z),(.071,.806,.747),W,.031)
        p.box((-.792,-1.878,z+.12),(.045,.11,.043),G,.01)
        if lod<2:p.label(label,(-.797,-1.629,z),Y,Z,.073,G)
    if lod<3:
        for k in range(5):
            o=X*(.137*k-.66)-2.413*Y+Z*1.918
            p.rod(o,o+.255*Z,.051,T,12)
            p.rod(o+.237*Z,o+.268*Z,.056,O,12)
            p.rod(o+.052*Z,o+.072*Z,.055,G,12)
        p.box((.692,-2.386,2.081),(.608,.403,.332),W,.041)
        p.box((.692,-2.386,2.195),(.622,.41,.048),O,.011)

def payload(new,lod):
    rear=new('Dock','MISSION_MODULES')
    rear.box((0,-2.74,1.993),(2.388,.168,2.138),D,.077)
    rear.box((0,-2.647,2.412),(2.222,.04,.827),W,.016)
    for s in (-1,1):
        rear.box((s*1.26,-2.675,2.456),(.338,.362,1.221),G,.086)
        rear.box((s*1.322,-2.755,2.425),(.142,.28,1.114),W,.053)
        rear.box((s*1.193,-2.869,2.398),(.053,.038,.671),A,.014)
        rear.box((s*1.187,-2.888,2.061),(.081,.042,.065),L,.015)
        rear.box((s*.847,-2.897,1.64),(.153,.453,1.774),T,.033)
        for z in (1.054,2.288):
            rear.rod((s*.847,-2.898,z),(s*.847,-3.242,z),.108,G,16)
            rear.rod((s*.847,-3.194,z),(s*.847,-3.26,z),.076,O,12)
    rear.box((0,-2.982,.696),(2.247,.35,.203),G,.038)
    rear.box((0,-3.116,.711),(1.68,.115,.117),T,.032)
    pod=new('Science','STORAGE',(0,-2.848,1.551))
    pod.box((0,-2.991,1.583),(2.095,.439,1.401),G,.101)
    for s in (-1,1):
        pod.box((s*.483,-3.129,1.524),(.92,.266,1.147),W,.062)
        pod.box((s*.48,-3.266,1.807),(.463,.034,.083),G,.01)
        pod.box((s*.48,-3.293,1.808),(.21,.024,.036),T,.01)
        pod.box((s*.47,-3.264,1.187),(.799,.024,.056),O,.007)
        if lod<2:pod.label('SAMPLE  0%d'%(1 if s<0 else 2),(s*.48,-3.272,1.566),X,Z,.067,G)
    if lod<3:
        pod.label('O D Y S S E Y',(0,-3.223,2.173),X,Z,.078,W)
        rear.label('N O M A D    /    SCIENCE',(0,-2.621,2.48),X,Z,.072,G)
    # Hinged rear cover and slide-out drone landing pallet. Keep the roof clear for takeoff.
    bay=new('DroneBay','MISSION_MODULES')
    bay.box((0,-2.912,2.335),(2.237,.647,.082),D,.026)
    bay.box((0,-2.919,3.034),(2.237,.646,.094),P,.038)
    for s in (-1,1):
        bay.box((s*1.08,-2.95,2.69),(.111,.555,.687),G,.026)
        bay.box((s*.915,-2.961,2.426),(.066,.522,.056),T,.012)
    cap=new('BayLid','DOORS',(0,-3.243,3.025))
    cap.box((0,-3.24,2.704),(2.102,.129,.673),W,.05)
    cap.box((0,-3.312,2.91),(1.685,.028,.061),G,.014)
    if lod<3:
        cap.label('N O M A D',(0,-3.313,2.668),X,Z,.168,G)
        cap.label('01     /     AERIAL   SURVEY',(0,-3.313,2.497),X,Z,.046,D)
    tray=new('Tray','MISSION_MODULES',(0,-2.94,2.432))
    tray.box(tray.pivot,(1.735,.544,.048),G,.019)
    for s in (-1,1):
        tray.box(tray.pivot+s*.733*X+.028*Z,(.039,.5,.021),O,.004)
    sense=new('Survey','SENSORS')
    for s in (-1,1):
        sense.box((s*.307,3.234,1.466),(.082,.064,.073),B,.017)
        sense.rod((s*.307,3.259,1.466),(s*.307,3.286,1.466),.031,T,12)
        sense.rod((s*.307,3.28,1.466),(s*.307,3.292,1.466),.022,S,12)
        sense.box((s*1.43,.319,2.898),(.251,.338,.123),G,.039)
        sense.rod((s*1.55,.33,2.903),(s*1.586,.33,2.903),.046,S,16)
        sense.box((s*.916,1.926,3.357),(.318,.466,.104),G,.033)
        sense.box((s*.916,2.151,3.359),(.264,.031,.042),L,.007)
        sense.box((s*1.08,-2.201,3.318),(.153,.351,.079),G,.023)
        sense.box((s*1.08,-2.201,3.377),(.117,.267,.058),A,.017)
    sense.lathe((0,1.923,3.303),Z,[(0,.28),(.109,.251),(.192,.203)],G,28)
    sense.rod((0,1.923,3.489),(0,1.923,3.611),.193,S,28)
    sense.rod((0,1.923,3.61),(0,1.923,3.65),.203,P,28)
    comm=new('Array','COMMS')
    comm.box((0,-1.501,3.409),(1.019,.775,.11),G,.038)
    comm.box((0,-1.501,3.497),(1.077,.835,.089),W,.041,(X,Y*.994+Z*.109,Z*.994-Y*.109))
    for s in (-1,1):
        a=X*.902*s-Y*1.489+Z*3.346
        comm.rod(a,a+.127*Z,.064,G,12)
        comm.rod(a+.101*Z,a+.555*Z-.078*Y,.017,T,9,.009)

# Nomad pivots for stock Explorer hardware. Translations are from the local mesh pivot.
shared={'PilotSeat':(-.76,SEAT,1),'CopilotSeat':(.76,SEAT,1),
        'RotationStick':(-.405,1.50,1.726),'Throttle':(-1.113,1.21,1.726),
        'NavigationDisplay':(-.76,.37,-5.4),'SystemsDisplay':(-.71,.37,-5.4)}

# Nomad local player collision and pressure envelope. Half-widths derived in UE from full dimensions.
def colliders():
    boxes=[]
    def add(key,center,dims): boxes.append((key,center,dims))
    add('Floor',(0,0,.936),(2.345,5.42,.148))
    add('Landing',(0,PORT,.935),(3.155,1.166,.15))
    add('Wall',(0,-2.704,2.015),(2.65,.132,2.16))
    add('Wall',(0,2.58,1.995),(2.52,.53,2.11))
    add('Ceiling',(0,0,3.138),(2.931,5.246,.151))
    add('Console',(0,2.214,1.462),(2.31,.289,.92))
    add('Bench',(1.146,-.895,1.488),(.746,2.072,.963))
    add('Lab',(0,-2.365,1.474),(2.298,.674,.93))
    add('Locker',(-1.006,-1.631,1.886),(.361,.871,1.757))
    for s in (-1,1):
        add('Seat',(s*.76,1.212,1.683),(.57,.655,1.355))
        add('Sill',(s*1.158,1.384,1.391),(.132,2.423,.808))
        add('Wall',(s*1.458,1.285,2.373),(.178,2.235,1.38))
        add('Wall',(s*1.273,-1.845,2.012),(.399,1.648,2.109))
        add('Post',(s*1.377,.201,1.989),(.372,.114,2.073))
    add('Wall',(1.463,PORT,2.019),(.17,1.169,2.039))
    add('PortHatch',(-1.517,PORT,2.033),(.152,1.126,2.046))
    for i in range(4):add('Tread%d'%i,(-1.71-.305*i,PORT,.76-.2*i),(.312,.974-.04*i,.08))
    return boxes

def assembly(parts):
    result=[]
    for name,p in parts.items():
        if name in ('Wheel','Wishbone','Strut'):
            for j in range(4):
                s,f=(-1 if j%2==0 else 1),(1 if j<2 else -1)
                x,z={'Wheel':(WHEEL,R),'Wishbone':(1.014,R),'Strut':(1.148,1.24)}[name]
                result.append((name+str(j),name,p.collection,(s*x,f*AXLE,z),180 if s<0 else 0))
        else:result.append((name,name,p.collection,tuple(p.pivot),0))
    # Reuse the pallet profile for the two nested, overlapping drawer leaves.
    for i,z in enumerate((2.383,2.397)):
        result.append(('Slide%d'%i,'Tray','MISSION_MODULES',(0,-2.94,z),0))
    for k,v in shared.items():
        result.append((k,k,'STEERING' if k in ('RotationStick','Throttle') else 'INTERIOR',v,0))
    result.append(('PassengerDisplay','NavigationDisplay','INTERIOR',(.76,.37,-5.4),0))
    return result
