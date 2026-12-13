"""NOMAD 02 derivative parts. Coordinates are G1 metres, with the same datum and pivots."""
from nomad import *
import nomad as stock

# The G2 lower pan, transparent bow and header all use the same monotonic port-to-starboard mapping.
def bow(width,nose,z,lod):
    # Tangent corner rails transition to a slightly crowned central windscreen.
    r=.49*width
    q=(10,7,4,3)[lod]
    a=[(width-r+r*cos(i),nose-r+.88*r*sin(i),z) for i in arc(0,pi/2,q)]
    half=a+[(x*(width-r),nose-.12*r*x*x,z) for x in arc(1,0,q)[1:]]
    row=[(-x,y,z) for x,y,z in half[:-1]]+list(reversed(half))
    assert all(a[0]<b[0] for a,b in zip(row,row[1:]))
    return row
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

# Keep common panel tooling, hardpoints, the rover envelope and Atlas addressing.
# The shell's sections are coordinated with the brow, windscreen and inset lamp gasket.
def side(p,s,points,x0,x1,m):
    p.prism([(s*x0,y,z) for y,z in points],[(s*x1,y,z) for y,z in points],m)

def contour(p, points, width, depth, material):
    for a,b in zip(points,points[1:]):
        d=(V(b)-V(a)).normalized()*.009
        p.beam(V(a)-d,V(b)+d,width,depth,material)

def ring(p,pos,axis,r0,r1,t,material,n=16):
    p.lathe(pos,axis,[(-t/2,r0),(-t/2,r1-.004),(t*.28,r1),(t/2,r0+.002)],material,n,True)

class Retain:
    # Adjacent G1 pieces that are already instanced from the master need no duplicated mesh.
    def __init__(self,pivot,lod):self.pivot=V(pivot);self.lod=lod
    def __getattr__(self,name):return lambda *a,**kw:None

class Trim(Part):
    def box(self,c,size,m,*args,**kw):
        # Replace the 01 mission screen and the blank starboard cover.
        if self.name=='Lab' and abs(c[0]-1.106)<.0001 and c[2]<1.5:
            # Keep the sill-side drawers above the rear steering envelope.
            c=(.996,c[1],c[2])
            size=(.372,size[1],size[2])
        if self.name=='Lab' and 1.214<c[0]<1.4 and 2.10<c[2]<2.64:return
        if self.name=='Threshold' and c[0]>1.5 and 1.52<c[2]<1.68:return
        super().box(c,size,m,*args,**kw)
    def label(self,txt,*a,**kw):
        if 'EXPEDITION' in txt.replace(' ','') or 'AERIAL' in txt:return
        if self.lod>=2:return
        if self.name=='Lab' and self.lod>0:return
        return super().label(txt,*a,**kw)

def combine(target,part,remap=None):
    offset=len(target.vertices)
    target.vertices.extend(v+part.pivot-target.pivot for v in part.vertices)
    target.faces.extend(tuple(i+offset for i in f) for f in part.faces)
    target.slots.extend((remap or {}).get(m,m) for m in part.slots)
    target.smooth.extend(part.smooth)

def shell(p,g,b,lod):
    hero=lod<2
    detail=lod==0
    near=lod<3
    # Kicked up skids and recessed battery spine leave the hinge sweep and wheel wells free.
    lid(b,[(.405,.938,2.39,-2.415),(.46,1.01,2.54,-2.61),(.745,1.117,2.94,-2.962),
           (.956,1.165,3.04,-3.02),(.994,1.18,3.06,-2.893)],G)
    b.box((0,-.426,.855),(3.073,1.27,.29),G,.072)
    b.box((0,-.423,.982),(3.146,1.178,.036),D,.012)
    if near:
        for y in (-1.712,-.572,.568,1.708):
            b.box((0,y,.405),(1.79,1.119,.047),D,.02)
            if hero:
                for s in (-1,1):b.box((.827*s,y,.375),(.052,.848,.02),T,.007)
        for y in (-2.12,2.12):b.box((0,y,.724),(2.264,.244,.192),T,.022)
    for s in (-1,1):
        b.box((s*1.089,0,.656),(.132,5.06,.271),T,.028)
        side(b,s,[(-1.17,.81),(-.925,.492),(.646,.492),(1.123,.813),(1.151,1.124),(-1.223,1.124)],1.029,1.51,G)
        side(b,s,[(-1.048,.85),(-.887,.586),(.79,.586),(1.019,.811),(.934,.934),(-1.033,.934)],1.48,1.556,T)
        b.box((s*1.531,-.421,.81),(.111,1.16,.321),G,.048)
        b.box((s*1.591,-.426,.929),(.018,1.084,.024),O,.004)
        if hero:
            for k in range(4):b.box((1.597*s,-.42,.701+.052*k),(.012,1.03,.02),D,.005)
        for f in (-1,1):
            b.box((s*1.114,f*AXLE,.792),(.17,.734,.515),G,.043)
            b.box((s*1.103,f*AXLE,1.182),(.216,.281,.23),T,.034)
    # The front has a continuous stepped pressure bulkhead, no radiator intake.
    surface(b,[(.733,1.098,2.942),(.92,1.168,3.077),(1.16,1.194,3.205)],G,.096)
    surface(b,[(.74,1.103,2.97),(.844,1.145,3.085),(.873,1.151,3.094)],T,.066)
    surface(p,[(1.147,1.191,3.207),(1.24,1.204,3.282),(1.343,1.229,3.292)],W,.073)
    surface(p,[(1.343,1.231,3.292),(1.527,1.288,3.289),(1.598,1.305,3.271)],G,.071)
    surface(p,[(1.591,1.305,3.27),(1.688,1.451,3.246),(1.795,1.591,3.142)],W,.071)
    surface(p,[(1.794,1.59,3.144),(1.846,1.598,3.122),(1.873,1.595,3.11)],G,.097)
    if near:
        surface(p,[(1.821,1.601,3.139),(1.833,1.601,3.134)],T,.022)
        p.label('O D Y S S E Y',(0,3.302,1.469),-X,Z,.088,W)
        p.label('N O M A D',(0,3.25,1.682),-X,Z,.074,G)
    # Raked panoramic laminate. No split on the pilot centreline. Only two load-bearing
    # corner stiles ahead of the crew and a continuous header hoop above their eye line.
    rows=[(1.867,1.596,3.114),(2.13,1.572,3.036),(2.506,1.522,2.835),
          (2.809,1.457,2.602),(3.039,1.374,2.329)]
    surface(g,rows,'Glass',.012)
    surface(p,[rows[-1],(3.103,1.38,2.251)],G,.077)
    surface(p,[rows[0],(1.889,1.597,3.11)],B,.034)
    for s in (-1,1):
        strip(g,[[(s*w,.202,z),(s*w,y-.49*w,z)] for z,w,y in rows],'Glass',(-s*.012,0,0))
        strip(p,[[(s*w,.169,z),(s*w,y-.49*w,z)] for z,w,y in (rows[-1],(3.103,1.38,2.251))],G,(-s*.095,0,0))
        for yy in (None,.217):
            line=[(s*(w-.009),y-.49*w if yy is None else yy,z) for z,w,y in rows]
            contour(p,line,.051 if yy is None else .092,.07,G)
            if hero:contour(p,[(x+s*.034,y,z) for x,y,z in line],.012,.014,T)
        # Side glazing sill sits on the wheelhouse, sloping inboard to preserve elbow space.
        p.box((s*1.17,1.324,1.357),(.07,2.381,.734),P,.035)
        p.box((s*1.131,-1.904,1.38),(.131,1.802,.788),G,.036)
        p.box((s*1.377,1.293,1.802),(.463,2.254,.066),W,.036)
        p.box((s*1.535,1.26,1.848),(.136,2.187,.052),G,.014)
        p.box((s*1.402,.208,1.413),(.206,.12,.901),G,.024)
        side(p,s,[(.126,1.758),(.225,1.751),(.225,3.066),(.126,3.066)],1.343,1.49,G)
        p.box((s*1.342,-1.839,1.77),(.413,1.528,.035),G,.012)
        p.box((s*1.22,1.359,1.719),(.085,2.31,.089),G,.019)
        # Buttressed air treatment cassette above aft wheel. Lower access cutbacks follow the fender.
        side(p,s,[(-2.723,1.761),(-1.03,1.76),(-1.043,3.101),(-2.375,3.091),(-2.722,2.82)],1.276,1.494,W)
        p.box((s*1.374,-1.119,1.45),(.315,.186,.868),W,.034)
        p.box((s*1.354,-2.601,2.44),(.222,.294,1.175),W,.044)
        side(p,s,[(-2.637,2.172),(-2.42,1.969),(-1.11,1.969),(-1.11,2.951),(-2.36,2.951),(-2.637,2.681)],1.482,1.518,G)
        shape=[(-2.602,2.193),(-2.403,2.003),(-1.144,2.003),(-1.144,2.916),(-2.352,2.916),(-2.602,2.67)]
        side(p,s,shape,1.516,1.545,P)
        side(p,s,[(-2.581,2.557),(-2.421,2.376),(-1.174,2.376),(-1.174,2.858),(-2.33,2.858)],1.539,1.56,G)
        if near:
            for k in range(7 if hero else 4):
                p.box((1.571*s,-2.312+.062*k,2.602),(.037,.019,.314),T,.006,(X,.95*Y-.312*Z,.312*Y+.95*Z))
            p.label('02',(1.567*s,-1.505,2.612),s*Y,Z,.294,W)
            p.box((s*1.551,-1.874,2.143),(.028,.29,.082),G,.013)
            p.box((s*1.568,-1.874,2.146),(.018,.194,.024),T,.006)
            if detail:
                p.label('AIR   /   SERVICE',(s*1.55,-1.514,2.144),s*Y,Z,.039,G)
                for y in (-2.393,-1.227):
                    for z in (2.073,2.33):p.rod((s*1.545,y,z),(s*1.557,y,z),.013,T,8)
        # Access side shoulder with inset shore power socket.
        side(p,s,[(.152,1.012),(.91,.992),(1.32,1.624),(1.29,1.79),(.16,1.79)],1.177,1.561,W)
        if near:
            p.box((s*1.568,.7,1.312),(.023,.417,.335),G,.034)
            p.box((s*1.588,.7,1.312),(.044,.373,.288),P,.028)
            p.box((s*1.611,.721,1.41),(.015,.191,.023),T,.008)
            if hero:p.label('DC',(s*1.612,.698,1.281),s*Y,Z,.066,G)
        # Swept paired optical rails follow the curvature. The dark central mount carries the stereo pair.
        def track(lo,hi,z0,z1,depth):
            pts=[]
            for a in arc(lo,hi,(10,7,4,2)[lod]):
                x=.638+.632*sin(a)
                z=z0+(z1-z0)*((a-lo)/(hi-lo))**2
                y=3.313-.059-.547*(1-cos(a))
                pts.append((s*x,y+depth,z))
            return pts
        for z in (1.488,1.547):
            line=track(-.24,1.175,z,z+.012,0)
            strip(p,[line,[(x,y,z+.028) for x,y,z in line]],L,(-s*.019,-.042,0))
        p.rod((s*.402,3.244,1.469),(s*.402,3.312,1.469),.063,T,16)
        p.rod((s*.402,3.312,1.469),(s*.402,3.32,1.469),.046,S,16)
        p.rod((s*.402,3.319,1.469),(s*.402,3.324,1.469),.021,B,12)
        # Outboard recovery eyes are attached to the ends of the lower crash member.
        p.box((s*.798,3.016,1.039),(.245,.197,.178),G,.032)
        ring(p,(s*.799,3.148,1.036),Y,.053,.087,.1,O,16)
        if hero:
            p.box((s*.962,2.885,1.21),(.048,.155,.185),G,.009)
            p.rod((s*.942,2.912,1.278),(s*.981,2.984,1.278),.038,S,12)
    # Shallow single bow, faired aft antenna radome, flush service strips and narrow lidar crown.
    lid(p,[(3.046,1.448,2.319,-2.742),(3.128,1.499,2.257,-2.762),(3.227,1.435,2.082,-2.688),
           (3.291,1.249,1.814,-2.501),(3.317,.968,1.636,-2.334)],W)
    lid(p,[(3.283,1.174,1.63,-2.307),(3.32,1.129,1.585,-2.238)],G)
    for s in (-1,1):
        p.box((s*1.381,-.43,3.077),(.181,4.369,.096),G,.021)
        p.box((s*1.453,-.486,3.148),(.127,1.345,.142),W,.027)
        p.box((s*1.532,-.464,3.134),(.09,.817,.078),G,.022)
        p.box((s*1.58,-.464,3.121),(.018,.645,.034),L,.007)
        p.box((s*1.419,.474,3.106),(.174,.446,.093),G,.027)
        p.rod((s*1.478,.479,3.114),(s*1.538,.479,3.104),.044,S,12)
        if near:p.box((s*1.089,-.36,3.311),(.042,3.123,.044),T,.008)
    if near:
        for k in range(6):p.box((0,-1.889+.496*k,3.323),(1.977,.48,.022),D,.011)
    lid(p,[(3.315,.632,-.835,-2.171),(3.399,.543,-.968,-2.096),(3.425,.401,-1.082,-1.91)],P)
    p.lathe((0,1.444,3.289),Z,[(0,.278),(.048,.251),(.067,.224)],G,24)
    p.lathe((0,1.444,3.354),Z,[(0,.221),(.071,.218)],S,24)
    p.lathe((0,1.444,3.419),Z,[(0,.233),(.023,.219),(.037,.154)],W,24)
    for s in (-1,1):
        p.box((s*1.09,-2.139,3.316),(.128,.322,.049),G,.014)
        p.box((s*1.09,-2.139,3.353),(.091,.223,.035),A,.011)

def running_set(w,arm,dam,lod):
    fine=lod<2
    n=(64,40,24,14)[lod]
    # Compliant tread carrier with a recessed woven load path to a sealed in-hub drive.
    profile=[(-.196,.635),(-.266,.693),(-.24,.753),(.24,.753),(.266,.693),(.239,.635)]
    if fine:profile=[(-.205,.635),(-.264,.659),(-.27,.721),(-.22,.753),(.219,.753),(.27,.721),(.273,.681),(.245,.639)]
    w.lathe((0,0,0),X,profile,B,n,True)
    w.lathe((0,0,0),X,[(-.204,.358),(-.198,.475),(.19,.493),(.246,.452),(.219,.367)],G,n,True)
    w.lathe((0,0,0),X,[(-.223,.192),(-.122,.306),(.13,.319),(.205,.218),(.258,.182)],T,n//2)
    ring(w,.238*X,X,.37,.449,.064,P,n)
    ring(w,.278*X,X,.167,.198,.029,O,n)
    w.rod(.225*X,.297*X,.169,G,n//2)
    w.rod(.296*X,.306*X,.094,P,n//2)
    if fine:
        ring(w,.264*X,X,.651,.667,.022,T,n)
        ring(w,.267*X,X,.394,.41,.014,T,n)
        ring(w,.304*X,X,.097,.109,.008,T,n//2)
        w.label('O D Y',(.308,0,0),Y,Z,.044,G)
    k=(36,28,18,12)[lod]
    for i in range(k):
        u=Y*cos(2*pi*i/k)+Z*sin(2*pi*i/k)
        v=X.cross(u)
        for s in (-1,1) if lod<3 else (1,):
            a=.375*s if lod<3 else 0
            w.box(u*.765+(s*.125*X if lod<3 else X*0),(.269 if lod<3 else .505,(.074,.092,.141,.179)[lod],.050),G,.011,
                  (X*cos(a)+v*sin(a),v*cos(a)-X*sin(a),u))
            if lod==0:w.box(u*.789+s*.158*X,(.155,.018,.006),B,0,(X*cos(a)+v*sin(a),v*cos(a)-X*sin(a),u))
        if fine:
            for s in (-1,1):
                a=.452*u+.056*s*v
                b=.669*u-.046*s*v
                w.beam(.208*X+a,.224*X+b,.034,.029,T if s==1 else G,X)
                if lod==0:w.beam(-.16*X+a,-.168*X+b,.043,.045,G,X)
            w.box(X*.252+.701*u,(.068,.065,.105),B,.011,(X,v,u))
        elif lod==2:w.beam(.177*X+.467*u+.05*v,.19*X+.655*u-.065*v,.071,.079,T,X)
    if lod>=2:w.lathe((0,0,0),X,[(-.176,.46),(-.178,.662),(.135,.65),(.142,.456)],G,n,True)
    for i in range(5):
        u=Y*cos(2*pi*i/5)+Z*sin(2*pi*i/5)
        v=X.cross(u)
        pts=[.147*u-.057*v,.374*u-.015*v,.395*u+.119*v,.178*u+.047*v]
        w.prism([.19*X+pt for pt in pts],[.249*X+pt for pt in pts],P)
        if fine:
            w.beam(.249*X+.227*u+.006*v,.249*X+.349*u+.049*v,.034,.022,G,X)
            for r in (.133,.426):w.rod(X*(.29 if r<.3 else .261)+r*u,X*(.307 if r<.3 else .276)+r*u,.014,T if r<.3 else G,8)
    # Inset the inner bead relative to the kingpin. Retain the same hub, outer face,
    # rolling radius and hardpoints. A narrower inner shoulder clears the tub at full lock.
    for v in w.vertices:
        if v.y*v.y+v.z*v.z>.344**2:v.x=.068+.78*v.x
    # Short-travel parallelogram with a shroud on the lower link and wiper at the strut end.
    for s in (-1,1):
        for z in (-.107,.107):
            arm.beam((.018,s*.254,z),(.558,s*.044,z),.119 if z<0 else .084,.076,T)
        if lod<3:arm.rod((0,s*.219,-.11),(0,s*.315,-.11),.067,G,10)
    arm.rod((.55,0,-.181),(.55,0,.19),.1,G,12 if fine else 7)
    arm.rod((.416,0,0),(.729,0,0),.09,T,12 if fine else 7)
    if fine:
        arm.prism([(.08,-.253,z) for z in (-.176,-.138)]+[(.08,.253,z) for z in (-.138,-.176)],
                  [(.563,-.112,z) for z in (-.155,-.117)]+[(.563,.112,z) for z in (-.117,-.155)],G)
        for s in (-1,1):arm.rod((.553,.077*s,.048),(.553,.127*s,.048),.043,T,10)
    dam.rod(X*0,X*.5,.041,T,12 if fine else 7)
    dam.rod(X*.024,X*.335,.067,G,14 if fine else 7)
    if fine:
        for i in range(6):
            a=.219+i*.037
            dam.rod(X*a,X*(a+.027),.075-i*.004,G,12)
        dam.rod(X*.17,X*.202,.071,T,12)

def arches(p,lod):
    for f in (1,-1):
        for s in (-1,1):
            center=Y*(f*AXLE)+Z*R
            def curve(x,r,a=19,b=184):
                return [center+s*x*X+r*(f*Y*cos(t*DEG)+Z*sin(t*DEG)) for t in arc(a,b,(28,19,11,7)[lod])]
            def down(v):return -.039*V((0,v.y-f*AXLE,v.z-R)).normalized()
            strips=[curve(1.101,1.011),curve(1.545,1.055),curve(1.964,1.032),curve(2.119,.999)]
            if lod>1:strips.pop(1)
            strip(p,strips,W,down)
            strip(p,[curve(2.122,.998),curve(2.136,.958),curve(2.09,.955)],G,down)
            if lod<2:
                strip(p,[curve(2.123,.997,53,124),curve(2.127,.986,53,124)],T,(-s*.033,0,0))
                for a in (34,83,138,169):
                    v=curve(2.09,.978,a,a)[0]
                    p.rod(v,v+X*.051*s,.014,T,8)
            v=center+1.657*s*X+.96*f*Y+.347*Z
            base=(X,.94*Y+.342*f*Z,.94*Z-.342*f*Y)
            p.box(v,(.898,.123,.205),G,.043,base)
            p.box(v+s*.179*X+f*.068*Y+.026*Z,(.367,.019,.042),L if f>0 else A,.007,base)
            p.box(v+s*.347*X+f*.052*Y+.095*Z,(.031,.041,.135),L if f>0 else A,.008,base)
            if lod<3:
                for k in range(2):
                    o=v+X*s*(-.148-k*.114)
                    p.rod(o,o+f*.081*Y,.049,T,10)
                    p.rod(o+f*.078*Y,o+f*.085*Y,.035,L,10)
                p.box(center+1.797*s*X-.969*f*Y+.029*Z,(.615,.081,.329),G,.022)
                p.box(center+2.116*s*X-.972*f*Y+.09*Z,(.022,.046,.125),O,.007)


def mission(p,lod):
    # Twin handrails help the passenger brace without reaching over either controller.
    up=(.39*Y+.921*Z).normalized()
    n=X.cross(up)
    for s in (-1,1):
        p.box((s*.845,1.23,1.03),(.67,.886,.046),T,.018)
        p.box((s*.756,1.042,1.053),(.55,.65,.032),B,.012)
        p.box((s*1.107,1.453,1.817),(.15,1.607,.104),G,.03)
        p.box((s*1.106,1.701,1.873),(.155,.693,.017),T,.007)
        p.box((s*1.118,1.82,1.886),(.081,.327,.021),B,.006)
        p.box((s*.767,2.185,1.961),(.666,.287,.298),D,.052)
        p.box((s*.761,2.079,2.123),(.585,.319,.036),G,.016)
        p.box((s*.763,1.926,2.131),(.527,.016,.013),T,.004)
        p.box((s*.758,1.916,1.791),(.699,.125,.018),T,.009)
        p.box((s*.646,.77,1.074),(.541,.137,.092),G,.024)
        p.box((s*.646,.695,1.076),(.174,.017,.023),L,.005)
        for x in (.76+s*.315,):
            p.rod((x,1.267,1.735),(x,1.585,1.735),.033,B,14)
            for y in (1.29,1.569):p.rod((x,y,1.654),(x,y,1.74),.024,T,10)
        if lod<2:
            for i in range(10):p.box((s*1.116,1.709+.025*i,1.899),(.078,.009,.012),T,.002)
        # Twin recessed data tiles between the inherited avionics. Both lean at the same angle.
        o=s*.381*X+2.02*Y+1.931*Z
        p.box(o,(.216,.094,.314),G,.019,(X,-n,up))
        p.box(o+n*.051,(.178,.013,.25),S,.009,(X,-n,up))
        if lod>=2:continue
        o+=n*.06
        p.label('PROFILE' if s<0 else 'SURVEY',o+.093*up,X,up,.02,L)
        if s<0:
            for i in range(12):
                h=.02+.009*i+.026*sin(i*.92)
                p.box(o+X*(i-5.5)*.012+up*(h/2-.054),(.008,.002,h),C if i<7 else T,0,(X,-n,up))
            p.label('A   /   B',o-up*.086,X,up,.02,W)
        else:
            for j in range(3):
                p.label(('AIR','SOIL','CORE')[j],o+up*(.04-.045*j)-X*.032,X,up,.02,W)
                p.box(o+X*.048+up*(.04-.045*j),(.023,.002,.013),C if j!=1 else A,0,(X,-n,up))
    p.box((0,2.111,2.12),(.863,.194,.034),G,.013)
    p.box((0,1.971,1.726),(.532,.122,.112),G,.017)
    p.box((0,1.904,1.736),(.482,.018,.014),P,.004)
    for x in (-1.044,-.925,-.48,-.36):
        p.box((x,1.786,1.712),(.018,.115,.072),T,.007)
    if lod<2:
        p.label('O D Y S S E Y',(0,1.905,1.759),X,Z,.029,P)
        for s in (-1,1):
            o=X*(s*.76)+Y*2.02+Z*1.931+n*.061
            for j,txt in enumerate(('N','E','S','W')):
                a=j*pi*.5
                p.label(txt,o+X*(.09*sin(a))+up*(.09*cos(a)),X,up,.013,L)
            for a,b in [((-.051,-.061),(.018,-.026)),((.018,-.026),(-.024,.027)),((-.024,.027),(.029,.065))]:
                p.beam(o+X*a[0]+up*a[1],o+X*b[0]+up*b[1],.003,.002,A,n)
            for i,txt in enumerate(('TRK','MAP')):
                p.label(txt,o+X*.146+up*(.016-.05*i),X,up,.016,C)
        # Guarded emergency switch and replaceable high-wear face strip.
        p.box((-.42,1.771,1.68),(.128,.086,.009),O,.002)
        for i in range(6):
            p.box((-.974+.111*i,1.869,1.792),(.081,.054,.006),G,.002)
    p.box((.755,1.937,1.735),(.583,.144,.095),G,.017)
    p.rod((.504,1.817,1.726),(1.005,1.817,1.726),.024,T,10)
    for x in (.508,.999):p.rod((x,1.821,1.726),(x,1.956,1.726),.026,G,10)

def workspace(p,lod):
    p.box((1.312,-.546,2.364),(.204,1.074,.676),G,.043)
    p.box((1.204,-.546,2.364),(.04,.976,.559),S,.012)
    if lod<2:
        p.label('04    /    TRAVERSE',(1.18,-.287,2.574),-Y,Z,.047,L)
        for i,txt in enumerate(('ELEV','DRONE','ASSAY')):
            p.label(txt,(1.18,-.756,2.446-i*.127),-Y,Z,.032,W)
            p.box((1.18,-.846,2.406-i*.127),(.005,.253-i*.046,.012),C if i!=2 else A,0)
        for j in range(7):
            ps=[]
            for i in range(23):
                a=2*pi*i/22
                r=(.032+.021*j)*(1+.146*sin(3*a+.305*j)+.061*cos(5*a))
                ps.append((1.18,-.359+r*1.38*cos(a),2.327+r*sin(a)))
            for a,b in zip(ps,ps[1:]):p.rod(a,b,.0026,C if j in (1,5) else T,4)
        contour(p,[(1.175,-.18,2.183),(1.175,-.364,2.26),(1.175,-.312,2.362),(1.175,-.452,2.481)],.007,.007,A)
    p.box((1.107,-.533,1.932),(.471,1.027,.027),B,.012)
    for y in (-.963,-.592,-.221):
        p.box((1.042,y,1.96),(.223,.313,.036),T,.014)
        p.box((1.047,y,1.979),(.188,.243,.013),G,.006)
    for y in (-1.072,-.02):
        p.rod((1.135,y,2.094),(1.135,y,2.605),.02,T,10)
        for z in (2.102,2.595):p.rod((1.133,y,z),(1.24,y,z),.023,G,10)
    for s in (-1,1):
        p.box((s*.862,-1.238,2.928),(.425,1.802,.224),W,.047)
        for i in range(2):
            p.box((s*.652,-.807-.86*i,2.924),(.026,.811,.186),P,.014)
            p.box((s*.626,-.807-.86*i,2.893),(.032,.182,.026),T,.006)
        p.rod((s*.648,-.33,2.764),(s*.648,-2.104,2.764),.025,T,12)
        for y in (-.383,-1.206,-2.054):p.rod((s*.648,y,2.765),(s*.648,y,2.862),.026,G,10)
        p.box((s*.61,-1.044,1.021),(.046,1.71,.018),T,.004)
        p.box((s*.61,-1.044,1.031),(.018,1.519,.008),L,.003)
        p.box((s*.764,.844,1.817),(.421,.037,.365),G,.022)
        p.box((s*.764,.817,1.786),(.364,.04,.259),D,.012)
        p.box((s*.764,.787,1.891),(.365,.025,.043),T,.007)
        if lod<2:p.label('01    /    DRIVE' if s<0 else '02    /    SURVEY',(s*.764,.794,1.781),X,Z,.039,W)
        p.rod((s*.979,.815,1.602),(s*.979,.815,2.036),.022,G,10)
        for z in (1.61,2.027):p.rod((s*.979,.813,z),(s*.979,1.111,z),.021,T,10)
    p.box((0,-2.461,2.76),(2.012,.247,.069),G,.014)
    p.box((0,-2.387,2.722),(1.751,.063,.017),L,.007)

def entry(body,door,lod):
    for a in (-1,1):
        y=PORT+a*.638
        body.rod((-1.722,y,1.315),(-1.722,y,2.17),.022,T,12)
        body.rod((-1.722,y,1.56),(-1.722,y,2.08),.027,G,12)
        for z in (1.315,2.17):
            body.rod((-1.726,y,z),(-1.48,y,z),.026,T,10)
            body.rod((-1.73,y,z),(-1.691,y,z),.032,O,10)
        door.box((-1.572,PORT+a*.462,2.347),(.023,.027,.807),B,.006)
        door.rod((-1.588,PORT+a*.315,3.071),(-1.588,PORT+a*.339,3.071),.074,T,12)
    body.box((-1.592,PORT,.827),(.035,1.018,.024),L,.005)
    body.box((-1.46,PORT,1.008),(.19,1.092,.026),D,.009)
    body.box((1.584,PORT,1.453),(.036,.868,.428),P,.019)
    body.box((1.607,PORT,1.617),(.021,.256,.054),G,.009)
    if lod<2:
        door.label('ODYSSEY    /    02',(-1.587,PORT,1.425),-Y,Z,.045,G)
        body.label('SERVICE',(1.606,PORT,1.451),Y,Z,.063,G)
    door.box((-1.58,PORT,2.917),(.046,.444,.078),G,.014)
    door.box((-1.608,PORT,2.917),(.014,.309,.023),L,.006)

def equipment(p,cap,lod):
    for s in (-1,1):
        p.box((s*1.067,-3.036,1.527),(.093,.31,1.329),G,.033)
        p.box((s*1.094,-3.156,1.571),(.085,.16,1.288),P,.022)
        p.box((s*1.105,-3.247,1.538),(.062,.025,.477),L,.008)
        p.box((s*.898,-3.061,2.425),(.038,.443,.096),T,.012)
        p.box((s*.316,-2.74,2.466),(.203,.093,.015),O,.004)
        p.box((s*.316,-2.737,2.478),(.162,.059,.013),T,.003)
        p.rod((s*.698,-3.242,3.029),(s*.947,-3.242,3.029),.053,G,12)
        for z in (1.155,1.925):
            p.box((s*1.075,-3.233,z),(.099,.092,.104),T,.015)
            p.rod((s*1.076,-3.271,z),(s*1.076,-3.29,z),.029,O,10)
        cap.box((s*.871,-3.311,2.649),(.072,.025,.332),G,.011)
        cap.box((s*.872,-3.328,2.536),(.037,.018,.093),O,.005)
    p.box((0,-2.887,3.086),(2.222,.661,.059),G,.019)
    p.box((0,-2.875,3.126),(2.186,.603,.047),W,.021)
    if lod<2:cap.label('02   /   AERIAL   SURVEY',(0,-3.313,2.535),X,Z,.046,D)

keep=('HatchPane','Science','Tray','Tread0','Tread1','Tread2','Tread3')
def evolve(lod):
    parts={}
    def new(name,grp,pivot=(0,0,0)):
        if name in keep or name in ('Survey','Array'):return Retain(pivot,lod)
        parts[name]=Trim(name,grp,lod,pivot)
        return parts[name]
    p=new('Coachwork','BODY')
    shell(p,new('Panorama','GLASS'),new('Keel','CHASSIS'),lod)
    arches(p,lod)
    running_set(new('Wheel','WHEELS'),new('Wishbone','SUSPENSION'),new('Strut','SUSPENSION'),lod)
    stock.access(new,lod)
    combine(p,parts.pop('Threshold'))
    entry(p,parts['PortHatch'],lod)
    stock.deck(new,lod)
    mission(parts['FlightDeck'],lod)
    workspace(parts['Lab'],lod)
    stock.payload(new,lod)
    combine(parts['Dock'],parts.pop('DroneBay'))
    equipment(parts['Dock'],parts['BayLid'],lod)
    return parts
