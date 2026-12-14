"""MANTIS 01. Metres, +Y forward, +Z up. Reuse the ODYSSEY panel and seal tooling."""
import sys, math
from pathlib import Path
from mathutils import Vector as V, Matrix
from math import pi, sin, cos
art=Path(__file__).resolve().parents[3]
sys.path[:0]=[str(art/'Nomad/Source'),str(art/'Nomad/G2/Source')]
from evolve import Part,strip,ring,contour,arc,side,W,P,G,T,B,D,S,L,A,C,O,H,X,Y,Z,DEG
import export_master,mobile_finish
R=.51
AXLE=1.59
TRACK=1.314
POD=1.407
OPEN=2.602
HUB=1.294
FLOOR=.34
SEAT=.19
HINGE=(.21,.025,2.105)
stock={'PilotSeat':(0,SEAT,FLOOR),'RotationStick':(.355,SEAT+.26,FLOOR+.726),'Throttle':(-.353,SEAT-.03,FLOOR+.726)}
# Components that move around a distinct pivot never share a mesh with the hull.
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

def shell(p,sensor,lamp,lod):
    fine=lod<2
    form(p,[(-2.298,.508,.618,.878,.431),(-2.182,.693,.445,1.008,.589),(-1.53,.745,.281,1.131,.67),
            (-.844,.726,.218,.881,.658),(-.624,.772,.192,.333,.706),(.674,.748,.192,.335,.695),
            (1.014,.74,.221,.859,.654),(1.826,.736,.337,.881,.646),(2.327,.68,.455,.63,.498),
            (2.458,.413,.516,.613,.336)],G)
    # Cockpit underside and crush rails.
    p.box((0,.048,.288),(1.477,1.493,.091),D,.026)
    form(p,[(-1.768,.401,.253,.376,.334),(-.474,.615,.164,.255,.553),(.578,.621,.164,.259,.583),
            (1.87,.586,.275,.428,.512),(2.313,.46,.421,.565,.425)],T)
    # The nose carries a recessed optical channel and two clamshell service covers.
    form(p,[(1.168,.743,.669,1.066,.647),(1.325,.75,.644,1.096,.641),
            (1.907,.751,.614,.929,.648),(2.321,.665,.591,.738,.568),(2.449,.434,.601,.658,.401)],W)
    form(sensor,[(1.988,.182,.832,.91,.119),(2.242,.153,.739,.807,.105),(2.393,.128,.641,.737,.077)],G)
    sensor.box((0,2.393,.691),(.207,.036,.078),S,.017)
    sensor.rod((0,2.388,.691),(0,2.421,.691),.034,T,18 if fine else 8)
    sensor.rod((0,2.418,.691),(0,2.427,.691),.026,S,16 if fine else 8)
    p.box((0,2.448,.552),(.677,.071,.087),G,.021)
    if fine:p.label('O D Y S S E Y',(0,2.486,.55),-X,Z,.044,W)
    # A tapered spine carries the cooling pack, inverter and conformal antenna.
    form(p,[(-2.268,.528,.865,1.173,.43),(-2.059,.702,.854,1.391,.595),
            (-1.458,.722,.821,1.58,.584),(-.88,.712,.753,1.82,.571),(-.645,.701,.338,1.948,.54)],W)
    form(p,[(-2.183,.467,1.182,1.273,.389),(-1.5,.49,1.425,1.607,.402),(-.801,.472,1.724,1.942,.365)],G)
    form(sensor,[(-1.691,.204,1.533,1.618,.174),(-1.08,.228,1.783,1.87,.188),(-.76,.199,1.887,1.959,.154)],P)
    p.box((0,-2.223,1.013),(1.127,.135,.216),G,.04)
    p.box((0,-2.296,1.021),(.826,.021,.132),D,.008)
    if fine:p.label('M  A  N  T  I  S',(0,-2.31,1.03),X,Z,.089,W)
    for s in (-1,1):
        p.box((s*.724,-.002,.268),(.113,1.713,.137),T,.019)
        for y in (-AXLE,AXLE):
            p.box((s*.658,y,.475),(.174,.746,.268),G,.024)
        # Only the starboard side is closed. A clear boarding sill spans the left opening.
        if s==1:
            side(p,s,[(-.702,.31),(.771,.31),(.813,1.154),(-.603,1.241)],.666,.811,G)
            side(p,s,[(-.544,.455),(.672,.555),(.714,1.087),(-.537,1.122)],.785,.836,W)
            p.label('M A N T I S',(.838,.134,.82),Y,Z,.1,G)
            p.box((.843,-.312,.621),(.029,.32,.056),G,.009)
        # Lower crash cleats, optics and navigation lights.
        lamp.beam((s*.247,2.379,.671),(s*.647,2.127,.828),.03,.027,L,X)
        p.beam((s*.244,2.364,.661),(s*.64,2.115,.814),.068,.06,G,X)
        p.beam((s*.378,2.323,.47),(s*.592,2.146,.451),.087,.061,T)
        p.box((s*.333,2.321,.48),(.127,.072,.084),O,.015)
        sensor.rod((s*.376,-2.243,.797),(s*.376,-2.302,.797),.081,G,12)
        sensor.rod((s*.376,-2.3,.797),(s*.376,-2.311,.797),.057,S,12)
        lamp.box((s*.441,-2.299,.912),(.261,.051,.024),A,.006)
        for i in range(10 if fine else 4):
            t=i/(9 if fine else 3)
            p.box((s*.313,-1.852+.923*t,1.412+.482*t),(.17,.031 if fine else .103,.041),T,.006,(X,.912*Y+.41*Z,.912*Z-.41*Y))
        # The fore and aft wheel shoulders contain clear lateral pockets for the lift units.
        for f in (-1,1):
            def pt(x,y,z):return V((x*s,y*f,z))
            def top(level,rows,m):
                # A double fold stiffens the overhang without a through-strut in the slide path.
                seq=[]
                for y,inner,outer,high,low in rows:
                    seq.append([pt(inner,y,high),pt(inner+.118,y,high+.025),pt(outer-.138,y,low+.047),pt(outer,y,low)])
                strip(p,seq,m,(0,0,-level))
            if f==1:
                rows=[(.761,.688,1.096,1.564,1.50),(.941,.693,1.804,1.584,1.522),
                    (1.136,.68,1.966,1.571,1.522),(1.684,.677,2.026,1.532,1.504),
                    (2.003,.666,1.926,1.523,1.492),(2.206,.604,1.677,1.498,1.481),
                    (2.266,.561,1.381,1.324,1.208),(2.319,.534,1.141,1.067,.877)]
            else:
                rows=[(.749,.71,1.068,1.719,1.532),(.94,.697,1.858,1.728,1.551),
                    (1.288,.699,2.029,1.735,1.583),(1.836,.684,2.014,1.682,1.542),
                    (2.12,.626,1.865,1.59,1.52),(2.209,.592,1.661,1.542,1.487),
                    (2.278,.55,1.48,1.351,1.253),(2.311,.508,1.137,1.119,.943)]
            top(.068,rows,W)
            # Outboard cover lips and radiused end plates.
            edge=[pt(b,y,e-.024) for y,_,b,_,e in rows]
            strip(p,[edge,[v-.056*Z for v in edge]],G,(-s*.044,0,0))
            p.beam(pt(.68,.823,.566),pt(.966,.835,1.491),.125,.137,G)
            p.beam(pt(.679,2.26,.693),pt(1.018,2.287,1.303),.13,.152,G)
            p.beam(pt(.694,2.328,.79),pt(1.554,2.322,1.068),.148,.13,G)
            p.beam(pt(1.557,2.318,1.07),pt(1.845,2.259,1.254),.132,.122,G)
            lamp.beam(pt(.766,2.403,.828),pt(1.529,2.397,1.08),.031,.039,L if f==1 else A,X)
            lamp.beam(pt(1.525,2.394,1.08),pt(1.83,2.331,1.26),.029,.034,L if f==1 else A,X)
            p.box(pt(1.346,2.302,.926),(.468,.157,.183),G,.032)
            for j in range(3 if fine else 1):
                v=pt(1.21+j*.132,2.373,.92)
                p.rod(v,v+f*.028*Y,.06,T,16 if fine else 8)
                lamp.rod(v+f*.025*Y,v+f*.032*Y,.046,L if f>0 or j==0 else A,14 if fine else 8)
            # Inboard hinge blocks carry both ends of the guide tracks.
            for y in (.886,2.282):
                p.box(pt(.933,y,1.287),(.539,.116,.177),G,.018)
                p.box(pt(1.25,y,1.291),(.456,.095,.11),T,.012)
            if fine:
                # Flush fastener channel on the inboard fold. Outboard edge marks the lift cassette.
                def skin(k,t):
                    y,a,b,hi,lo=rows[k]
                    return pt(a+.118,y,hi+.025).lerp(pt(b-.138,y,lo+.047),t)+.003*Z
                for t,span in ((.073,.089),(.903,.01)):
                    strip(p,[[skin(k,t),skin(k,t+span)] for k in range(1,6)],G,(0,0,-.014))
                for k in (1,3,5):
                    v=skin(k,.117)
                    p.rod(v-.01*Z,v+.004*Z,.011,T,10)
                for k in (1,4):
                    near=lambda t:skin(k,t).lerp(skin(k+1,t),.21)
                    strip(p,[[near(.16),near(.905)],[near(.16)+f*.008*Y,near(.905)+f*.008*Y]],T,(0,0,-.008))
                # Mark rail side and cartridge release on each removable top panel.
                strip(p,[[skin(2,.85),skin(2,.897)],[skin(2,.85).lerp(skin(3,.85),.37),skin(2,.897).lerp(skin(3,.897),.37)]],O,(0,0,-.009))
                tangent=(skin(3,.36)-skin(2,.36)).normalized()
                p.label('LIFT   /   0%d'%(1+(s>0)+2*(f<0)),skin(2,.37).lerp(skin(3,.37),.29)+.004*Z,tangent,-f*X,.037,G)
            # Bonded wheel-arch liner, with 115 mm bump allowance.
            def arcrow(x,r):
                return [pt(x,AXLE+r*cos(a),R+r*sin(a)) for a in arc(0,pi,(24,14,10,7)[lod])]
            strip(p,[arcrow(.758,.69),arcrow(1.518,.685),arcrow(1.756,.65)],G,(0,0,-.023))
            strip(p,[arcrow(1.755,.65),arcrow(1.758,.631)],T,(-s*.016,0,0))
            sensor.box(pt(1.762,1.585,1.157),(.054,.345,.069),G,.009)
            lamp.box(pt(1.793,1.585,1.162),(.016,.219,.023),A,.003)

def nacelle(p,fan,arm,lod):
    fine=lod<2
    n=(64,44,26,16)[lod]
    # Bell mouth, inlet rub band and annular motor. Local Z is the thrust axis.
    p.lathe((0,0,0),Z,[(-.078,.519),(-.066,.562),(.038,.575),(.072,.563),(.086,.531),(.067,.496),(-.051,.497)],G,n,True)
    p.lathe((0,0,0),Z,[(-.049,.568),(-.044,.589),(.026,.594),(.061,.574),(.058,.563)],W,n,True)
    ring(p,.082*Z,Z,.518,.545,.012,T,n)
    if fine:
        ring(p,-.064*Z,Z,.531,.554,.012,T,n)
        for i in range(12):
            t=i*pi/6;u=cos(t)*X+sin(t)*Y
            p.rod(.555*u+.06*Z,.555*u+.076*Z,.008,T,8)
    p.rod(-.092*Z,.052*Z,.108,G,n//2)
    for j in range(5 if fine else 3):
        t=j*2*pi/(5 if fine else 3);u=cos(t)*X+sin(t)*Y;v=Z.cross(u)
        p.beam(.086*u-.064*Z,.501*u+.053*v-.063*Z,.032,.021,T,Z)
    fan.lathe((0,0,0),Z,[(-.031,.107),(.055,.114),(.092,.077),(.096,.037)],T,n//2)
    count=11
    for i in range(count):
        t=i*pi*2/count
        u=cos(t)*X+sin(t)*Y;v=Z.cross(u)
        rows=[(.092,-.027,.022,.033),(.235,-.029,.078,.031),(.402,.027,.141,.015),(.454,.109,.178,.009)]
        if lod>1:rows=rows[::3]
        strip(fan,[[u*r+a*v+Z*(.013+h),u*r+b*v+Z*(.013-h)] for r,a,b,h in rows],G,(0,0,-.006))
    if fine:ring(fan,.096*Z,Z,.043,.055,.008,G,16)
    # The moving rails attach to two opposed clevises at the duct tangent.
    for s in (-1,1):
        p.box((0,s*.603,-.006),(.238,.11,.128),G,.018)
        p.rod((0,s*.623,-.063),(0,s*.623,.072),.064,T,18 if fine else 8)
        arm.box((-.067,s*.686,0),(1.134,.075,.077),T,.011)
        arm.box((.256,s*.685,.04),(.452,.069,.04),G,.006)
        p.box((-.311,s*.68,0),(.764,.083,.095),G,.011)
        if fine:p.box((-.251,s*.681,.052),(.374,.057,.01),T,.002)
    for t in (0,pi):
        u=cos(t)*X+sin(t)*Y
        p.box(.586*u,(.05,.29,.067),G,.014)
        p.box(.615*u,(.016,.211,.022),C,.005)

def rolling(w,a,d,lod):
    n=(48,32,20,12)[lod];count=(28,22,16,12)[lod]
    fine=lod<2
    w.lathe((0,0,0),X,[(-.176,.393),(-.19,.429),(-.137,.487),(.136,.487),(.188,.442),(.178,.384)],B,n,True)
    w.lathe((0,0,0),X,[(-.149,.229),(-.094,.271),(.139,.277),(.164,.251),(.151,.218)],G,n,True)
    w.rod(-.18*X,.182*X,.132,T,n//2)
    w.rod(.181*X,.209*X,.115,G,n//2)
    ring(w,.166*X,X,.225,.26,.023,T,n)
    if fine:
        ring(w,.179*X,X,.383,.406,.021,T,n)
        ring(w,.208*X,X,.072,.084,.009,O,n//2)
        w.label('M 1',.211*X,Y,Z,.048,W)
    for j in range(count):
        a0=j*2*pi/count
        u=Y*cos(a0)+Z*sin(a0);v=X.cross(u)
        for s in (-1,1) if fine else (1,):
            angle=s*.409 if fine else (-1)**j*.24
            w.box(.498*u+(.084*s if fine else 0)*X,(.191 if fine else .339,.061 if fine else .098,.024),G,.004,
                  (X*cos(angle)+v*sin(angle),v*cos(angle)-X*sin(angle),u))
        if fine:
            points=[(.263,-.027),(.316,.004),(.401,-.044),(.401,-.016),(.326,.034),(.264,-.004)]
            w.prism([r*u+t*v-.122*X for r,t in points],[r*u+t*v+.138*X for r,t in points],T if j%2 else G)
            w.box(.448*u+.172*X,(.041,.061,.066),G,.006,(X,v,u))
        else:w.beam(.262*u+.04*v,.407*u-.041*v,.028,.182,T,X)
    for j in range(7):
        a0=j*2*pi/7
        u=Y*cos(a0)+Z*sin(a0);v=X.cross(u)
        pts=[.084*u-.031*v,.227*u-.079*v,.262*u+.002*v,.136*u+.039*v]
        w.prism([x+.125*X for x in pts],[x+.187*X for x in pts],W)
        if fine:w.rod(.235*u+.17*X,.235*u+.195*X,.011,G,8)
    for z in (-.075,.075):
        for s in (-1,1):
            a.beam((0,s*.244,z),(.51,s*.042,z),.079,.052,G)
            if fine:a.rod((0,s*.171,z),(0,s*.29,z),.047,T,10)
    a.rod((.494,0,-.127),(.494,0,.111),.067,T,10)
    a.rod(.477*X,.654*X,.085,G,10)
    d.rod(X*0,X*.479,.037,T,12 if fine else 7)
    d.rod(.008*X,.295*X,.062,G,16 if fine else 8)
    if fine:
        for j in range(5):d.rod(X*(.17+j*.027),X*(.19+j*.027),.071,G,14)
        d.rod(.049*X,.075*X,.069,T,18)

def glazing(p,window,door,pane,step,lod):
    fine=lod<2
    # The windscreen and bonded side panels end at a real overhead hinge.
    # Sectioning the glazing here leaves a 1.36 m opening above the port sill.
    # Fixed starboard half of the roof and rear pressure bulkhead.
    strip(p,[[(.215,y,z),(.42,y,z),(.615,y,z-.088)] for y,z in ((-.613,2.091),(-.293,2.159),(.455,2.158),(.747,2.017))],W,(0,0,-.087))
    form(p,[(-.737,.706,.321,1.986,.515),(-.596,.692,.33,2.062,.487)],G)
    # Windscreen rises as a single crowned surface. Thickened perimeter compression frame.
    lines=[]
    for y,z,w,bulge in [(1.884,.909,.693,.167),(1.691,1.217,.728,.167),(1.382,1.567,.71,.159),
                         (1.024,1.848,.671,.135),(.747,2.012,.596,.053)]:
        lines.append([(t*w,y-bulge*t*t,z-.089*t*t) for t in arc(-1,1,(18,14,10,6)[lod])])
    strip(window,lines,'Glass',(0,-.011,-.006))
    for row in (lines[0],lines[-1]):contour(p,row,.043,.061,G)
    def frame(s):
        return [(s*.812,.751,1.093),(s*.757,.734,1.473),(s*.68,.712,1.806),(s*.596,.694,1.923)]
    for s in (-1,1):
        arch=[r[0 if s<0 else -1] for r in lines]
        contour(p,arch,.046,.064,G)
        rim=frame(s)
        contour(p,rim,.057,.066,G)
        strip(window,[[v,k] for v,k in zip(arch,[(s*.786,.792,.888)]+rim)],'Glass',(-s*.009,0,0))
        p.beam(rim[0],arch[0],.056,.068,G)
        p.beam((s*.706,.754,.516),rim[0],.09,.103,G)
        if fine:contour(p,[(x+s*.029,y,z+.017) for x,y,z in arch],.01,.016,T)
        walls=door if s<0 else p
        glass=pane if s<0 else window
        aft=[(s*.804,-.565,1.178),(s*.752,-.564,1.501),(s*.674,-.56,1.834),(s*.604,-.552,1.979)]
        strip(glass,[[v,k] for v,k in zip(aft,rim)],'Glass',(-s*.011,0,0))
        for edge in (aft,[aft[0],rim[0]],[aft[-1],rim[-1]]):contour(walls,edge,.064,.076,G)
        if fine:
            contour(walls,[(x+s*.026,y,z-.029) for x,y,z in (aft[0],rim[0])],.014,.019,T)
            walls.box((s*.526,-.368,1.963),(.053,.297,.026),L,.005)
    # Port door rotates as a rigid gullwing with glass and lower fairing.
    strip(door,[[(-.612,y,z-.091),(-.445,y,z),(.199,y,z)] for y,z in ((-.556,2.086),(-.306,2.159),(.452,2.158),(.693,2.012))],W,(0,0,-.072))
    for y in (-.35,.462):
        p.rod((.211,y-.116,2.108),(.211,y+.116,2.108),.052,G,14)
        door.rod((.21,y-.048,2.105),(.21,y+.048,2.105),.062,T,12)
    side(door,-1,[(-.553,.363),(.709,.363),(.745,1.092),(-.562,1.184)],.702,.808,G)
    side(door,-1,[(-.524,.43),(-.187,.391),(.684,.536),(.711,1.052),(-.523,1.139)],.788,.842,W)
    side(door,-1,[(-.482,.458),(.585,.62),(.684,.622),(.679,.532),(-.262,.417)],.83,.853,G)
    door.label('M A N T I S',(-.846,.158,.82),-Y,Z,.119,G)
    door.label('O D Y S S E Y    /    0 1',(-.846,.16,.696),-Y,Z,.039,G)
    door.box((-.852,-.353,1.017),(.044,.288,.077),G,.012)
    door.box((-.88,-.353,1.014),(.027,.176,.029),O,.006)
    p.box((-.812,-.684,1.011),(.091,.151,.258),G,.023)
    p.box((-.863,-.687,1.058),(.019,.086,.052),C,.006)
    p.label('OPEN',(-.865,-.684,.968),-Y,Z,.034,W)
    step.box((0,0,-.032),(.59,1.214,.064),T,.012)
    step.box((0,0,.003),(.515,1.144,.012),B,.004)
    step.box((-.28,0,-.019),(.038,.91,.019),L,.007)
    for s in (-1,1):step.box((-.282,.532*s,-.017),(.033,.121,.039),O,.005)
    if fine:
        for i in range(10):step.box((0,-.48+i*.106,.012),(.421,.017,.007),G,.002)

def instruments(d,lod):
    fine=lod<2
    d.box((0,.049,.322),(1.451,1.434,.036),D,.012)
    d.box((0,1.207,.747),(1.354,.511,.473),G,.07)
    d.box((0,1.087,.972),(1.352,.601,.083),G,.023)
    for s in (-1,1):
        d.box((s*.149,.726,.409),(.205,.319,.077),G,.018)
        d.box((s*.149,.766,.448),(.173,.177,.038),B,.01,(X,.962*Y+.274*Z,.962*Z-.274*Y))
        d.box((s*.355,.298,.967),(.113,.515,.153),G,.024)
        d.beam((s*.35,.123,.589),(s*.355,.368,.938),.058,.049,T)
        d.box((s*.547,.911,.926),(.258,.443,.177),D,.032)
        d.box((s*.523,.762,1.029),(.183,.133,.037),T,.008)
        d.rod((s*.6,.836,1.062),(s*.6,.793,1.332),.025,T,12)
        d.rod((s*.6,.831,1.114),(s*.6,.796,1.286),.033,B,12)
        for y in (-.234,.442):d.box((s*.296,y,.367),(.048,.287,.051),T,.009)
        d.box((s*.485,-.495,1.043),(.218,.204,1.215),D,.024)
        for k in range(3):
            d.box((s*.49,-.38,.616+.351*k),(.181,.055,.312),P,.014)
            d.box((s*.49,-.35,.671+.351*k),(.094,.023,.027),G,.005)
    # Three instrument planes around the pilot. Fixed scales are backed by the runtime HUD.
    for k,(x,y,z,theta,width) in enumerate([(-.411,.976,1.148,25,.286),(0,1.067,1.163,0,.488),(.411,.976,1.148,-25,.286)]):
        center=V((x,y,z))
        Rz=Matrix.Rotation(theta*DEG,3,'Z')
        r=Rz@X;u=Rz@V((0,.383,.924)).normalized();n=r.cross(u)
        basis=(r,-n,u)
        def dot(a,b,c):return center+a*r+b*u+c*n
        def panel(a,b,c,w,h,t,m,bevel=.0015):d.box(dot(a,b,c),(w,t,h),m,bevel,basis)
        def text(txt,a,b,sz,m=L):d.label(txt,dot(a,b,.064),r,u,sz,m)
        def line(points,t,m,depth=.062):
            for (a,b),(aa,bb) in zip(points,points[1:]):
                start=dot(a,b,depth);end=dot(aa,bb,depth)
                along=(end-start).normalized();cross=n.cross(along)
                d.solid([start-t*cross,start+t*cross,end+t*cross,end-t*cross],[(0,3,2,1)],m)
        panel(0,0,-.034,width,.292,.133,G,.028)
        panel(0,0,.035,width-.012,.277,.012,T,.005)
        panel(0,0,.045,width-.022,.269,.012,B,.005)
        panel(0,0,.052,width-.046,.232,.013,S,.005)
        panel(0,.144,.03,width+.005,.019,.134,G,.006)
        if not fine:continue
        for s in (-1,1):
            for t in (-1,1):
                v=dot(s*(width/2-.021),t*.124,.051)
                d.rod(v,v+n*.006,.005,T,7)
        text(('01    POWER','02    TRAVERSE','03    SURVEY')[k],0,.091,.018)
        line([(-width*.39,.073),(width*.39,.073)],.0009,T)
        if k==1:
            for i in range(9):
                a=i*.0043
                line([(-.063+(.048+a)*1.422*cos(t)+.012*sin(4*t),-.019+(.021+a)*sin(t)+.013*cos(3*t+.05*i)) for t in arc(0,2*pi,27)],.00084,C if i in (1,8) else T,.06)
            line([(-.183,-.052),(-.124,-.037),(-.067,.007),(.011,-.029),(.074,.052)],.0027,O)
            for x1,y1 in ((-.183,-.052),(-.067,.007),(.074,.052)):d.rod(dot(x1,y1,.062),dot(x1,y1,.066),.005,L,9)
            line([(.144+.048*cos(t),-.003+.048*sin(t)) for t in arc(0,2*pi,36)],.0016,L)
            line([(.128,-.027),(.144,.032),(.159,-.027),(.144,-.014),(.128,-.027)],.0022,C)
            text('HDG',.143,-.077,.015)
        if k==0:
            for i,txt in enumerate(('BUS','PACK','LIFT','TEMP')):
                h=.036-.037*i
                text(txt,-.067,h,.014)
                for j in range(7):
                    panel(-.019+.016*j,h,.061,.011,.013,.002,C if j<6-(i%3) else T,0)
        if k==2:
            for a in (.029,.055,.078):line([(a*cos(t),-.018+a*sin(t)) for t in arc(0,2*pi,30)],.0013,T)
            line([(-.091,-.018),(.091,-.018)],.001,L)
            line([(0,-.103),(0,.065)],.001,L)
            line([(-.069,.021),(.0,-.018),(.033,.05)],.002,C,.063)
            panel(.043,.013,.064,.01,.01,.002,O)
    for j,txt in enumerate(('PWR','PARK','LIGHT','CRAB','HOP','VTOL','LAND')):
        x=(j-3)*.114
        d.box((x,.861,.989),(.109,.165,.107),G,.012)
        d.box((x,.771,.981),(.069,.041,.043),O if j in (1,6) else T,.009)
        if fine:
            d.label(txt,(x,.777,1.023),X,Z,.019,L)
            d.box((x,.749,.98),(.031,.007,.008),C if j!=6 else A,.002)
            if j in (0,6):
                for s in (-1,1):d.box((x+s*.044,.755,.981),(.011,.081,.063),T,.003)

def layout(lod):
    parts={}
    def add(key,group,pivot=(0,0,0)):
        parts[key]=Tool(key,group,lod,pivot)
        return parts[key]
    p=add('Fuselage','BODY')
    shell(p,add('Optics','SENSORS'),add('Beacons','LIGHTS'),lod)
    nacelle(add('Duct','LIFT_PODS'),add('Impeller','THRUSTERS'),add('Slide','LIFT_PODS'),lod)
    rolling(add('Wheel','WHEELS'),add('Arm','SUSPENSION'),add('Damper','SUSPENSION'),lod)
    glazing(p,add('Windshield','GLASS'),add('Gullwing','DOORS',HINGE),add('CanopyGlass','GLASS',HINGE),add('Step','DOORS'),lod)
    instruments(add('Console','COCKPIT'),lod)
    rows=[]
    for key,part in parts.items():
        if key in ('Wheel','Arm','Damper','Duct','Impeller','Slide'):
            for i in range(4):
                s=1 if i%2 else -1;f=1 if i<2 else -1
                x,z={'Wheel':(TRACK,R),'Arm':(.656,R),'Damper':(.737,.86)}.get(key,(POD,HUB))
                rows.append((key+str(i),key,part.collection,(s*x,f*AXLE,z),180 if s<0 else 0))
        else:rows.append((key,key,part.collection,(-.50,.035,.157) if key=='Step' else tuple(part.pivot),0))
    for key,pos in stock.items():rows.append((key,key,'SEATS' if key=='PilotSeat' else 'INTERIOR',pos,0))
    return parts,rows

def collision():
    return [('Deck',(0,.03,.298),(1.652,1.42,.084)),('Seat',(0,.161,.797),(.557,.566,.913)),
            ('Sill',(.755,.04,.896),(.131,1.344,1.159)),('Dash',(0,1.144,.82),(1.438,.724,1.042)),
            ('Spine',(0,-1.381,.89),(1.41,1.54,1.309)),('Prow',(0,1.933,.668),(1.391,.852,.483)),
            ('Gullwing',(-.777,.03,1.047),(.135,1.452,1.417)),('Step',(-.5,.035,.136),(.59,1.214,.064))]
