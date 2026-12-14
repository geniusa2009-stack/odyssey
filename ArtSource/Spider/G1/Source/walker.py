"""SPIDER G1. Y forward, X starboard, Z up. Layout in metres, part origins at the actual bearings."""
import sys, math
from pathlib import Path
from mathutils import Vector as V, Matrix
from math import pi, sin, cos
art=Path(__file__).resolve().parents[3]
sys.path[:0]=[str(art/'Nomad/Source'),str(art/'Nomad/G2/Source')]
from evolve import Part,strip,ring,contour,arc,side,W,P,G,T,B,D,S,L,A,C,O,H,X,Y,Z,DEG,lid
import export_master,mobile_finish
R=1.14
FLOOR=1.075
SEAT=.21
PILOT=-.53
HUB=.77
AXLE=2.37
TRACK=3.03
L1,L2=1.32,1.42
PIVOT=(1.46,1.19,1.59)
HINGE=(-1.09,-.08,FLOOR+1.942)
stock={'PilotSeat':(PILOT,SEAT,FLOOR),'CopilotSeat':(-PILOT,SEAT,FLOOR),
       'RotationStick':(PILOT+.355,SEAT+.26,FLOOR+.726),'Throttle':(PILOT-.353,SEAT-.03,FLOOR+.726)}
limb=('Upper','Lower','Barrel','Rod','Knuckle','Wheel')
corners=('FL','FR','RL','RR')
class Tool(Part):
    def label(self,*a,**kw):
        if self.lod<2:super().label(*a,**kw)

def form(p,rows,m):
    # Loft chamfered cross-sections along the longitudinal rail.
    pts=[]
    for y,w,f,t,top in rows:
        b=min(.105,(t-f)*.245)
        section=[(-w*.80,f),(-w,f+b),(-w,t-b),( -top,t),(top,t),(w,t-b),(w,f+b),(w*.80,f)]
        pts.extend((x,y,z) for x,z in section)
    caps=[tuple(range(8)),tuple(range(len(pts)-8,len(pts)))]
    for j in range(0,len(pts)-8,8):
        for i in range(8):
            a=j+i;b=j+(i+1)%8
            caps.append((a,b,b+8,a+8))
    p.solid(pts,caps,m)


def axial(p,axis,origin,radius,depth,paint=G,cap=W):
    """Opposed bearing cartridges with dust wiper, captive cover and stop identification."""
    u=V(axis);c=V(origin);r=radius
    n=(32,20,12,8)[p.lod]
    p.rod(c-u*depth,c+u*depth,r,paint,n)
    v=Z if abs(u.z)<.8 else X
    w=u.cross(v)
    for sign in (-1,1):
        d=u*sign
        k=c+d*depth
        if p.lod<2:
            ring(p,k,d,.79*r,r,.036,T,n)
            ring(p,k+d*.021,d,.69*r,.83*r,.022,B,n)
        p.rod(k+d*.003,k+d*.054,r*.75,cap,n,r*.645)
        p.rod(k+d*.054,k+d*.064,r*.305,D,n)
        if p.lod<2:
            ring(p,k+d*.066,d,r*.28,r*.34,.008,O,n)
            for a in arc(0,2*pi,6)[:-1]:
                b=k+.051*d+.52*r*(cos(a)*v+sin(a)*w)
                p.rod(b,b+d*.008,.012,T,6)
            p.box(k+v*r*.901+d*.021,(r*.26,.034,.017),O,.002,(w,v,d))

def suspension(upper,lower,sleeve,rod,k,lod):
    fine=lod<2
    # One azimuth bearing under the paired shoulder trunnions. Both links point down local +Y.
    axial(upper,X,(0,0,0),.284,.255,G,P)
    form(upper,[(.0,.219,-.144,.137,.193),(.28,.247,-.156,.184,.21),(.95,.182,-.143,.164,.124),(1.32,.142,-.115,.09,.107)],G)
    form(upper,[(.08,.246,.094,.155,.196),(.265,.258,.066,.242,.194),(.908,.206,.048,.208,.142),(1.26,.157,.032,.118,.139)],W)
    # The open yoke straddles a sealed planetary pitch drive.
    axial(lower,X,(0,0,0),.247,.205,G,W)
    for s in [-1,1]:
        side(upper,s,[(.15,.173),(.281,.18),(1.32,.073),(1.34,-.116),(1.131,-.193),(.298,-.14)],.177,.223,P)
        upper.beam((s*.189,.16,-.138),(s*.179,.887,-.138),.07,.071,T)
        if fine:
            side(upper,s,[(.367,.067),(.982,.034),(1.116,-.056),(.46,-.069)],.221,.23,G)
            upper.box((s*.234,.556,-.006),(.016,.187,.022),C,.003)
            upper.box((s*.228,.90,.026),(.009,.025,.068),O,.002)
            for j in range(3):
                upper.box((s*.228,.320+.035*j,-.083),(.009,.018,.034),O,.002)
            for y in (.266,.771,1.119):
                upper.rod((s*.216,y,.074),(s*.231,y,.074),.014,T,7)
            # Armoured lateral bus conduit, entering through a gland before the elbow.
            for y0,y1 in [(.218,.382),(.706,.936)]:
                upper.rod((s*.186,y0,-.177),(s*.186,y1,-.177),.026,B,10)
            upper.box((s*.187,.721,-.168),(.068,.061,.097),T,.008)
            upper.label('A C T   0 1',(s*.232,.678,.086),s*Y,Z,.048,G)
        lower.beam((s*.156,.08,-.03),(s*.128,L2-.1,0),.104,.173,T,X)
        side(lower,s,[(.055,-.146),(.31,-.201),(.944,-.159),(1.331,-.091),(1.359,.073),(.432,.115),(.17,.163)],.099,.169,G)
        side(lower,s,[(.124,.164),(.51,.138),(1.276,.11),(1.065,-.004),(.443,.021),(.239,-.053)],.164,.199,W)
        if fine:
            lower.rod((s*.156,.358,-.157),(s*.156,1.138,-.097),.039,B,12)
            lower.rod((s*.156,.505,-.145),(s*.156,.54,-.141),.047,O,12)
            for y in [.306,.906,1.129]:
                lower.rod((s*.193,y,.067),(s*.205,y,.067),.013,T,8)
            for j in range(3):
                lower.box((s*.202,1.1-.043*j,.055),(.012,.024,.068),O,.002)
    form(lower,[(.12,.122,.028,.147,.092),(.35,.202,.026,.187,.143),(.922,.17,.012,.15,.124),(1.294,.139,-.031,.13,.102)],P)
    lower.box((0,.68,.149),(.206,.302,.045),G,.018)
    if fine:
        lower.box((0,.68,.174),(.132,.193,.019),T,.008)
        lower.label('S  /  1',(0,.354,.193),X,Y,.071,G)
    axial(lower,X,(0,L2,0),.162,.16,T,G)
    # The barrel clevis and rod eye sit on the underside of the links.
    for p,y in ((upper,.115),(lower,.397)):
        p.box((0,y,-.172),(.174,.19,.177),T,.026)
        p.rod((-.144,y,-.228),(.144,y,-.228),.075,G,16 if fine else 8)
    n=(24,16,10,8)[lod]
    sleeve.lathe((0,0,0),Y,[(.005,.082),(.103,.115),(.196,.115),(.214,.092),(.611,.092),(.689,.073)],G,n)
    sleeve.rod((0,.135,0),(0,.204,0),.121,T,n)
    sleeve.rod((0,.554,0),(0,.582,0),.097,O,n)
    rod.rod((0,0,0),(0,.109,0),.089,T,n,.056)
    # Chrome travel section within the sleeves. End relative to moving gland, no exposed free end.
    rod.rod((0,.09,0),(0,.687,0),.052,T,n)
    if fine:
        for y in (.243,.276,.309,.342):
            ring(sleeve,(0,y,0),Y,.091,.098,.017,B,18)
        ring(sleeve,(0,.638,0),Y,.067,.093,.025,T,20)
    # Kingpin, steering drive and the inboard half of the hub. The wheel rotates independently.
    k.rod((-.642,0,-.096),(-.642,0,.216),.113,G,n)
    k.rod((-.642,0,-.06),(-.642,0,.031),.14,T,n)
    k.rod((-.662,0,0),(-.197,0,0),.159,T,n,.203)
    k.rod((-.43,0,0),(-.263,0,0),.215,G,n)
    if fine:
        ring(k,(-.395,0,0),X,.201,.225,.028,O,n)
        k.box((-.481,-.02,.116),(.152,.226,.154),G,.02)
        k.box((-.49,-.141,.147),(.126,.033,.056),C,.006)

def tire(p,lod):
    n=(72,48,28,20)[lod]
    fine=lod<2
    # An open-web flexible rim, two continuous edge hoops and opposed swept traction shoes.
    if fine:
        p.lathe((0,0,0),X,[(-.225,.539),(-.275,.605),(-.267,.677),(-.2,.71),(.196,.71),(.267,.677),(.275,.605),(.225,.539)],B,n,True)
        for s in (-1,1):
            ring(p,(s*.249,0,0),X,.537,.614,.04,G,n)
            ring(p,(s*.264,0,0),X,.575,.589,.021,T,n)
            ring(p,(s*.207,0,0),X,.479,.556,.055,T,n)
        for j in range(36 if lod==0 else 24):
            theta=2*pi*j/(36 if lod==0 else 24)
            for s in (-1,1):
                rows=[]
                for u,r,dt in [(0,.768,0),(.152,.768,.061),(.273,.707,.102),(.287,.646,.112)]:
                    rows.append([(s*u,r*cos(theta+dt+a),r*sin(theta+dt+a)) for a in (-.04,.04)])
                strip(p,rows,D if j%3 else G,lambda v:V((0,-v.y,-v.z)).normalized()*.064)
                k=V((0,cos(theta+.04),sin(theta+.04)))
                if lod==0:p.box(s*.121*X+k*.762,(.143,.024,.014),B,.003,(X,k.cross(X),k))
    else:
        # One closed tread cross-section and broad lugs at distance.
        p.lathe((0,0,0),X,[(-.245,.5),(-.269,.663),(-.161,.735),(.161,.735),(.269,.663),(.245,.5)],B,n,True)
        for j in range(20 if lod==2 else 14):
            a=2*pi*j/(20 if lod==2 else 14)
            u=Y*cos(a)+Z*sin(a)
            p.box(.742*u,(.472,.10,.053),D,0,(X,u.cross(X),u))
    for j in range(10):
        t=2*pi*j/10
        def pt(radius,angle,offset):
            return (offset,radius*cos(angle+t),radius*sin(angle+t))
        profile=[(.234,-.04),(.505,.085),(.541,.188),(.486,.245),(.259,.14)]
        p.prism([pt(r,b,.052) for r,b in profile],[pt(r,b,.169) for r,b in profile],P if j%2 else T)
        if fine:
            p.beam(pt(.266,-.02,-.155),pt(.51,-.213,-.117),.078,.066,G,X)
            p.rod(pt(.476,.147,.165),pt(.476,.147,.182),.019,G,8)
            p.rod(pt(.456,.153,.17),pt(.456,.153,.175),.021,T,8)
    p.lathe((0,0,0),X,[(-.29,.203),(-.196,.294),(.141,.294),(.203,.255),(.23,.218),(.24,.083)],G,n//2)
    p.rod((.223,0,0),(.263,0,0),.204,W,n//2,.189)
    p.rod((.262,0,0),(.28,0,0),.104,G,n//2)
    if fine:
        ring(p,(.204,0,0),X,.229,.264,.049,T,n//2)
        ring(p,(.265,0,0),X,.149,.173,.017,O,n//2)
        p.label('01',(.284,0,0),Y,Z,.083,P)
        for j in range(8):
            u=Y*cos(j*pi/4)+Z*sin(j*pi/4)
            p.rod(X*.205+u*.246,X*.223+u*.246,.014,G,8)

def cage(body,crown,glass,door,pane,board,rack,lod):
    p=body;q=crown
    fine=lod<2
    F=FLOOR
    # Bolt-on battery sled and a continuous load ring. The corner crossmembers take the limb loads.
    lid(p,[(.655,1.117,1.05,-1.36),(.742,1.234,1.235,-1.495),(.933,1.314,1.391,-1.58)],G)
    lid(p,[(.841,1.335,1.32,-1.574),(.94,1.451,1.49,-1.605),(F,1.471,1.566,-1.556)],T)
    p.box((0,.04,F-.023),(2.68,2.615,.044),D,.012)
    for s in (-1,1):
        for t in (-1,1):
            p.box((s*1.162,t*1.194,.99),(.71,.513,.338),G,.058)
            p.rod((s*1.46,t*1.19,.831),(s*1.46,t*1.19,1.341),.237,T,24 if fine else 10)
            p.rod((s*1.46,t*1.19,1.049),(s*1.46,t*1.19,1.274),.284,G,24 if fine else 10)
            if fine:
                ring(p,(s*1.46,t*1.19,1.25),Z,.247,.294,.044,P,28)
                ring(p,(s*1.46,t*1.19,1.194),Z,.272,.289,.026,O,22)
                p.box((s*1.36,t*1.438,1.094),(.221,.098,.121),G,.022)
                p.rod((s*1.36,t*1.479,1.116),(s*1.36,t*1.508,1.114),.041,S,12)
                p.box((s*1.36,t*1.485,1.047),(.111,.028,.019),L,.004)
        p.box((s*1.229,.01,.823),(.286,1.519,.139),B,.029)
        if s==1:
            p.box((1.391,-.094,.983),(.089,1.621,.124),G,.021)
        p.rod((s*.851,-1.21,.693),(s*.851,.75,.693),.047,T,12)
        p.box((s*.624,.05,.662),(.115,.404,.04),G,.01)
        p.box((s*.624,.05,.639),(.043,.24,.012),L,.003)
    # Cantilever nose, recessed sensor bridge and spare dark impact shoe.
    form(p,[(.807,1.349,F-.09,F+.487,1.21),(1.27,1.334,F-.106,F+.582,1.143),(1.576,1.243,F-.014,F+.495,1.137),
            (1.802,1.064,F+.152,F+.411,.908)],W)
    form(p,[(1.406,1.139,F-.059,F+.109,1.012),(1.74,1.096,F+.047,F+.21,.96),(1.834,.879,F+.143,F+.181,.76)],G)
    p.box((0,1.769,F+.298),(1.967,.146,.189),G,.041)
    p.box((0,1.852,F+.284),(.836,.043,.127),P,.019)
    if fine:p.label('O D Y S S E Y',(0,1.876,F+.284),-X,Z,.081,G)
    # Replaceable lip around the down-looking stereo bar. Split at the two cartridge sockets.
    p.box((0,1.752,F+.451),(1.218,.116,.051),T,.015)
    p.box((0,1.813,F+.455),(.198,.041,.039),D,.009)
    for s in (-1,1):
        p.box((s*.745,1.687,F+.426),(.344,.114,.059),P,.017)
        p.box((s*.659,1.744,F+.414),(.081,.027,.023),O,.004)
        p.box((s*.717,1.851,F+.317),(.467,.033,.042),L,.009)
        p.box((s*.872,1.864,F+.249),(.146,.028,.028),A,.006)
        p.rod((s*.59,1.839,F+.234),(s*.59,1.874,F+.234),.049,T,16 if fine else 7)
        p.rod((s*.59,1.871,F+.234),(s*.59,1.889,F+.234),.032,S,14 if fine else 7)
        if fine:
            p.box((s*.907,1.282,.914),(.257,.197,.106),G,.026)
            p.rod((s*.907,1.316,.934),(s*.907,1.416,.852),.069,T,16)
            p.rod((s*.907,1.422,.851),(s*.907,1.441,.836),.046,S,16)
            p.box((s*.481,1.703,F+.061),(.12,.116,.139),O,.025)
    # Glass follows four matching hoops. Wraparound corners clear the outer joints.
    hood=[(.484,1.407,1.681,.749),(.744,1.424,1.727,.764),(1.34,1.392,1.597,.83),(1.697,1.267,1.301,.765),(1.845,1.135,.991,.652)]
    def loop(z,w,nose,start):
        return [V((w*sin(a), start+(nose-start)*cos(a),z+F)) for a in arc(-pi/2,pi/2,(28,18,12,10)[lod])]
    rows=[loop(*r) for r in hood]
    strip(glass,rows,'Glass',lambda v:-V((v.x,v.y-.61,0)).normalized()*.012)
    for row in [rows[0],rows[-1]]:contour(q,row,.077,.072,G)
    for sideIndex in (0,-1):
        contour(q,[r[sideIndex] for r in rows],.085,.099,T)
    # Rear pressure wall, gasket, overhead service channels.
    form(q,[(-1.441,1.074,F-.039,F+1.713,.87),(-1.234,1.34,F-.01,F+1.892,1.004),
            (-1.021,1.402,F+.002,F+1.862,1.058)],P)
    lid(q,[(F+1.796,1.19,1.172,-1.298),(F+1.881,1.179,1.113,-1.312),(F+1.962,1.055,.982,-1.208)],G)
    lid(q,[(F+1.9,1.157,1.046,-1.288),(F+1.991,.992,.929,-1.176),(F+2.014,.891,.783,-1.079)],W)
    q.box((0,.82,F+1.974),(.787,.302,.22),T,.05)
    q.box((0,.958,F+1.986),(.721,.074,.125),G,.026)
    for s in (-1,1):
        q.rod((s*.217,.972,F+1.983),(s*.217,1.024,F+1.974),.056,S,14 if fine else 7)
        q.box((s*.414,.27,F+1.78),(.079,.922,.03),L,.007)
        q.box((s*.618,.818,F+1.851),(.45,.137,.103),G,.019)
        q.box((s*.618,.882,F+1.842),(.305,.025,.045),L,.008)
        q.box((s*.792,-.174,F+1.991),(.144,1.453,.053),D,.014)
        q.box((s*.793,-.174,F+2.022),(.093,1.168,.019),T,.004)
        if fine:
            q.box((s*.933,-.596,F+1.995),(.042,.46,.037),O,.008)
            q.rod((s*.213,1.023,F+1.977),(s*.213,1.034,F+1.975),.022,C,12)
            for y in [-.63,-.363,.136,.388]:q.box((s*.792,y,F+2.035),(.15,.04,.024),G,.006)
    q.rod((0,-.63,F+1.988),(0,-.63,F+2.081),.328,T,32 if fine else 12)
    q.rod((0,-.63,F+2.08),(0,-.63,F+2.15),.29,G,32 if fine else 12,.242)
    q.rod((0,-.63,F+2.15),(0,-.63,F+2.172),.211,P,32 if fine else 12)
    # Matching pressure leaves. Port is powered, starboard is a fixed emergency service panel.
    for s in (-1,1):
        a,b=(door,pane) if s<0 else (q,glass)
        lower=[(-.829,F+.034),(.624,F+.034),(.741,F+.496),(.588,F+.708),(-.691,F+.767),(-.828,F+.554)]
        side(a,s,lower,1.32,1.425,G)
        side(a,s,[(-.804,F+.119),(.565,F+.119),(.661,F+.467),(.559,F+.632),(-.653,F+.682),(-.803,F+.509)],1.408,1.473,W)
        a.box((s*1.475,-.11,F+.172),(.024,1.203,.042),T,.005)
        a.box((s*1.496,-.646,F+.461),(.061,.229,.107),G,.019)
        a.box((s*1.525,-.646,F+.47),(.026,.137,.042),O,.008)
        if fine:
            a.label('S P I D E R',(s*1.476,.002,F+.483),s*Y,Z,.136,G)
            a.label('T E R R A I N    /    0 1',(s*1.477,-.024,F+.337),s*Y,Z,.058,T)
            for y in [-.724,.52]:
                a.rod((s*1.46,y,F+.242),(s*1.489,y,F+.242),.013,T,6)
        aft=[(s*w,-.818 if z<1.697 else -.816,F+z) for z,w,y,start in hood]
        front=[r[-1 if s==1 else 0] for r in rows]
        strip(b,[[V(k),v] for k,v in zip(aft[1:],front[1:])],'Glass',(-s*.012,0,0))
        contour(a,aft,.084,.09,G)
        contour(a,[aft[1],front[1]],.083,.073,T)
        contour(a,[aft[-1],front[-1]],.097,.132,W)
        contour(a,[(s*1.439,-.828,F+.06),(s*1.439,-.821,F+.661)],.105,.118,T)
        contour(a,[(s*1.418,.671,F+.054),(s*1.428,.771,F+.763)],.083,.09,G)
        a.rod((s*1.09,-.838,F+1.942),(s*1.09,.706,F+1.942),.05,T,12)
        for y in (-.681,.389):a.box((s*1.146,y,F+1.878),(.116,.183,.137),T,.027)
        a.box((s*1.132,.134,F+1.831),(.061,.34,.055),L,.01)
        q.box((s*1.346,-.954,F+.91),(.166,.204,1.82),G,.035)
        q.box((s*1.415,-1.022,F+.796),(.092,.178,.477),G,.032)
        q.box((s*1.461,-1.021,F+.845),(.02,.131,.204),S,.005)
        q.box((s*1.473,-1.021,F+.755),(.014,.068,.018),C,.002)
        q.box((s*1.456,-1.024,F+.644),(.026,.082,.046),O,.008)
        if fine:q.label('OPEN',(s*1.474,-1.02,F+.857),s*Y,Z,.035,L)
    # Retracting tread has two retained drawer guides within the belly pan.
    board.box((0,0,0),(.623,1.148,.071),T,.023)
    board.box((0,0,.032),(.516,1.043,.044),B,.011)
    for y in (-.508,.508):
        board.box((.52,y,-.009),(.976,.086,.074),G,.012)
        board.box((-.276,y,.038),(.063,.106,.051),O,.008)
    board.box((-.311,0,.004),(.021,.646,.026),L,.004)
    if fine:
        for j in range(-8,9):board.box((0,j*.059,.054),(.422,.013,.009),D,.002)
    # Two isolator rails, sample rack and a four-point docking flange for a future drone.
    rack.box((0,-1.568,F+.67),(2.016,.43,1.268),G,.071)
    rack.box((0,-1.596,F+1.401),(1.884,.483,.193),T,.035)
    rack.box((0,-1.62,F+1.507),(1.312,.431,.081),D,.014)
    for s in (-1,1):
        rack.box((s*.468,-1.803,F+.764),(.841,.147,.891),P,.044)
        rack.box((s*.438,-1.889,F+.873),(.677,.029,.126),D,.011)
        rack.box((s*.474,-1.896,F+.492),(.596,.046,.067),G,.015)
        rack.box((s*.942,-1.743,F+.814),(.203,.239,1.284),T,.038)
        rack.box((s*.948,-1.873,F+1.154),(.117,.041,.306),A,.008)
        rack.box((s*.948,-1.873,F+.455),(.117,.041,.116),L,.012)
        for y in [-1.46,-1.768]:rack.rod((s*.515,y,F+1.537),(s*.515,y,F+1.598),.05,O,12)
        if fine:
            rack.label('R E C O N' if s==1 else 'S A M P L E',(s*.467,-1.907,F+.867),X,Z,.063,W)
            for x in (.229,.698):
                rack.box((s*x,-1.896,F+.342),(.073,.046,.122),T,.008)
    rack.box((0,-1.797,F+.18),(1.66,.144,.136),T,.026)
    if fine:rack.label('O D Y S S E Y',(0,-1.878,F+.174),X,Z,.083,W)

def controls(d,lod):
    F=FLOOR
    fine=lod<2
    # A low two-person coaming with a dropping sight groove between the consoles.
    d.box((0,1.161,F+.407),(2.272,.341,.229),G,.041)
    for x in (PILOT,-PILOT):
        d.box((x,.862,F+.527),(.94,.092,.15),T,.021)
        d.box((x,.909,F+.473),(.983,.289,.194),G,.021)
        for s in (-1,1):
            d.box((x+s*.355,.294,F+.645),(.142,.479,.148),G,.024)
            d.box((x+s*.355,.298,F+.714),(.11,.329,.049),B,.014)
            d.beam((x+s*.33,.157,F+.18),(x+s*.355,.385,F+.673),.068,.093,T)
            d.box((x+s*.15,.662,F+.072),(.153,.277,.089),D,.019)
            d.box((x+s*.15,.697,F+.121),(.132,.207,.03),T,.007,(X,Y*.98+Z*.2,Z*.98-Y*.2))
            d.box((x+s*.276,-.131,F+.026),(.066,.935,.056),T,.012)
            if x>0:
                d.rod((x+s*.315,.266,F+.717),(x+s*.315,.516,F+.737),.026,T,12)
                d.rod((x+s*.315,.315,F+.719),(x+s*.315,.462,F+.734),.034,B,12)
        d.box((x,-.919,F+.761),(.93,.212,1.242),G,.025)
        for j in range(3):
            h=F+.384+j*.379
            d.box((x,-.79,h),(.825,.061,.329),P,.017)
            d.box((x,-.751,h+.046),(.157,.027,.048),G,.007)
        d.box((x,-.803,F+1.482),(.697,.14,.107),T,.023)
        d.box((x,-.726,F+1.482),(.486,.021,.03),L,.006)
    for side in (-1,1):
        d.rod((side*1.175,.906,F+.476),(side*1.175,.801,F+.952),.031,T,14)
        d.rod((side*1.175,.877,F+.589),(side*1.175,.822,F+.85),.042,G,14)
    # A dedicated pilot contact diagram, navigation, survey and sampling displays.
    for i,(x,y,w,yaw,title) in enumerate([(-.94,.945,.292,31,'TERRAIN'),(-.53,1.071,.483,0,'LIMB    LOAD'),
            (-.104,1.012,.307,-19,'GRADE'),(.443,1.09,.543,0,'TRAVERSE'),(.949,.971,.343,-29,'SCIENCE')]):
        yaw*=DEG
        r=V((cos(yaw),sin(yaw),0))
        u=Z*.926+r.cross(Z)*(-.377)
        n=r.cross(u)
        def pt(a,b,c):return V((x,y,F+.703))+r*a+u*b+n*c
        def box(a,b,c,w,h,l,m):d.box(pt(a,b,c),(w,l,h),m,.004,(r,-n,u))
        def text(s,a,b,h,m=L):d.label(s,pt(a,b,.061),r,u,h,m)
        def path(nodes,weight,m):
            for a,b in zip(nodes[:-1],nodes[1:]):
                start=pt(*a,.059)
                end=pt(*b,.059)
                off=n.cross(end-start).normalized()*weight
                d.solid([start-off,start+off,end+off,end-off],[(0,1,2,3)],m)
        box(0,0,-.018,w,.342,.106,G)
        box(0,0,.036,w-.013,.317,.018,T)
        box(0,0,.046,w-.026,.302,.014,B)
        box(0,0,.054,w-.049,.272,.008,S)
        box(0,.165,.035,w,.017,.141,D)
        if fine:
            text(title,0,.108,.019)
            path([(-w*.39,.089),(w*.39,.089)],.0015,T)
            for a in [-1,1]:
                for b in [-1,1]:
                    v=pt(a*(w/2-.017),b*.148,.047)
                    d.rod(v,v+.007*n,.007,G,8)
            if i==1:
                box(0,-.012,.06,.075,.116,.006,T)
                box(0,.013,.066,.066,.042,.006,C)
                for s in (-1,1):
                    for j in (-1,1):
                        b=-.019+.058*j
                        path([(.035*s,b-j*.016),(.08*s,b),(.105*s,b)],.005,L)
                        box(s*.109,b,.062,.022,.054,.006,C)
                        for k in range(5):
                            box(.168*s,b-.022+.011*k,.062,.028,.007,.004,T if k==4 else L)
            elif i in (0,3):
                for j in range(6):
                    path([((t-.5)*(w-.073),-.113+j*.029+.031*sin(5*t+j*.34)+.012*cos(14*t+j/3)) for t in arc(0,1,19)],.0015,T)
                path([(-w*.28,-.102),(-w*.124,-.034),(.026,-.05),(.058,.03),(.075,.052)],.003,O)
                path([(-.012,-.016),(0,.017),(.012,-.016),(0,-.01),(-.012,-.016)],.0025,L)
            elif i==2:
                path([(.088*cos(t),-.02+.088*sin(t)) for t in arc(0,2*pi,38)],.0016,C)
                for j in range(-3,4):
                    a=.04 if j==0 else .015
                    path([(-a,-.02+j*.019),(a,-.02+j*.019)],.0016,L)
                path([(-.096,-.014),(-.022,-.014),(0,-.025),(.022,-.014),(.096,-.014)],.003,O)
            else:
                for j,s in enumerate(['BUS','CORE','RADIO','SEAL']):
                    text(s,-.081,.041-.041*j,.017)
                    for k in range(7):box(-.026+.022*k,.041-.041*j,.061,.014,.017,.003,C if k<6-j%2 else T)
        # Guarded control row within the pilot's reach.
    for i,name in enumerate(['PWR','PARK','4WS','MODE','LIFT','LVL','LIGHT','SOS']):
        x=PILOT+(i-3.5)*.108
        m=O if i in (1,7) else T
        d.box((x,.784,F+.584),(.096,.108,.144),D,.007)
        d.box((x,.708,F+.595),(.057,.054,.041),m,.007)
        if fine:
            d.label(name,(x,.727,F+.632),X,Z,.018,L)
            d.box((x,.678,F+.592),(.033,.007,.009),A if i==7 else C,.002)
            if i in (0,7):
                for s in (-1,1):d.box((x+s*.041,.713,F+.603),(.013,.088,.086),T,.004)
    d.box((.506,.772,F+.599),(.758,.164,.13),D,.018)
    for j in range(4):
        d.rod((.287+.152*j,.746,F+.598),(.287+.152*j,.65,F+.598),.037,T,14 if fine else 7)
    if fine:d.label('S A M P L E     /     C O M M S',(.512,.683,F+.647),X,Z,.02,L)

def pose(i,ride=R,shift=0,spread=0,height=0,turn=0):
    """Return local bearing origins and rotations for the same two-link solver as Unreal."""
    s=1 if i%2 else -1
    f=1 if i<2 else -1
    foot=V((s*(TRACK+spread),AXLE*f+shift,HUB+height-ride+R))
    root=V((PIVOT[0]*s,PIVOT[1]*f,PIVOT[2]))
    tip=foot+V((-.642*s,0,.216))
    ray=tip-root
    axis=V((ray.x,ray.y,0)).normalized()
    plane=axis.cross(Z)
    d=ray.length
    angle=math.acos(max(-1,min(1,(d*d+L1*L1-L2*L2)/(2*L1*d))))+math.atan2(ray.z,ray.xy.length)
    knee=root+L1*(axis*cos(angle)+Z*sin(angle))
    def basis(a,b):
        y=(b-a).normalized()
        return Matrix([plane,y,plane.cross(y)]).transposed()
    m1=basis(root,knee)
    m2=basis(knee,tip)
    ram=root+m1@V((0,.115,-.228))
    end=knee+m2@V((0,.397,-.228))
    y=0 if s==1 else pi
    return {'Upper':(root,m1),'Lower':(knee,m2),'Wheel':(foot,Matrix.Rotation(y+turn,3,'Z')),
            'Knuckle':(foot,Matrix.Rotation(y,3,'Z')),'Barrel':(ram,basis(ram,end)),'Rod':(end,basis(end,ram))}

def layout(lod):
    parts={}
    def add(name,collection,pivot=(0,0,0)):
        parts[name]=Tool(name,collection,lod,pivot)
        return parts[name]
    cage(add('Sled','BODY'),add('Cabin','CABIN'),add('Windows','GLASS'),add('Port','CABIN',HINGE),
         add('PortGlass','GLASS',HINGE),add('Board','SUSPENSION'),add('Cassette','PAYLOAD'),lod)
    controls(add('Console','INTERIOR'),lod)
    suspension(add('Upper','JOINTS'),add('Lower','SUSPENSION'),add('Barrel','ACTUATORS'),add('Rod','ACTUATORS'),add('Knuckle','STEERING'),lod)
    tire(add('Wheel','WHEELS'),lod)
    rows=[]
    for key,part in parts.items():
        if key in limb:
            for i in range(4):
                rows.append((key+str(i),key,'LIMB_'+corners[i],tuple(pose(i)[key][0]),180 if i%2==0 and key in ('Knuckle','Wheel') else 0))
        else:rows.append((key,key,part.collection,(-.96,-.014,FLOOR-.342) if key=='Board' else tuple(part.pivot),0))
    for key,pos in stock.items():rows.append((key,key,'SEATS' if 'Seat' in key else 'INTERIOR',pos,0))
    return parts,rows

def collision():
    return [('Deck',(0,-.081,FLOOR-.064),(2.852,2.614,.128)),('Pilot',(PILOT,.18,FLOOR+.457),(.557,.566,.913)),
            ('Observer',(-PILOT,.18,FLOOR+.457),(.557,.566,.913)),('Sill',(1.378,-.033,FLOOR+.624),(.125,1.667,1.22)),
            ('Dash',(0,1.325,FLOOR+.369),(2.21,.891,.742)),('Bulkhead',(0,-1.284,FLOOR+.753),(2.84,.861,1.528)),
            ('Port',(-1.383,-.088,FLOOR+.726),(.14,1.74,1.488)),('Board',(-.96,-.014,FLOOR-.322),(.623,1.146,.084))]
