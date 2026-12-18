"""Factory geometry. Metres, +Y forward, tyre and shoulder family shared with SPIDER."""
from pathlib import Path
import sys,math,random
here=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(here.parents[1]/'Spider/G1/Source'))
from walker import art,Tool,form,axial,tire,ring,strip,export_master,mobile_finish,W,P,G,T,B,D,S,L,A,C,O,H,X,Y,Z,DEG,V,pi,sin,cos
from mathutils import Matrix
def layout(lod):
    pieces={}
    rows=[]
    fine=lod<2
    n=(36,24,14,10)[lod]
    def part(k,g='INFRASTRUCTURE',at=None):
        p=Tool(k,g,lod,(0,0,0))
        pieces[k]=p
        if at is not None:rows.append((k,k,g,at,0))
        return p
    def box(c,size,mat=G,b=.02):p.box(c,size,mat,b if fine else 0)
    def bolt(c,axis,r=.019):p.rod(V(c)-axis*.008,V(c)+axis*.017,r,T,8)
    def vent(x,y,z,w,h,a=1):
        box((x,y,z),(w,.05,h),B,.016)
        for j in range(7 if fine else 3):
            box((x,y+.031*a,z-h*.42+h*.84*j/(6 if fine else 2)),(w*.946,.044,.014 if fine else .032),T,.004)
    p=part('Keel','CHASSIS',(0,0,.9))
    form(p,[(-3.53,1.197,-.218,.34,1.391),(-3.29,1.53,-.431,.568,1.47),(2.65,1.521,-.44,.57,1.47),(3.535,1.36,-.294,.322,1.245)],G)
    box((0,-.711,.586),(3.536,4.92,.13),T,.037)
    for i in range(2):
        x=(-1 if not i else 1)*.824
        box((x,-.72,.653),(1.545,3.37,.026),D)
        for s in [-1,1]:
            box((x+s*.634,-.72,.681),(.073,3.81,.043),T)
            for y in [-2.05,.61]:
                box((x+s*.636,y,.725),(.183,.247,.107),O)
        if fine:
            for j in range(11):box((x,-2.25+.304*j,.671),(1.103,.033,.018),G,.004)
    for s in [-1,1]:
        for z in [-.25,.413]:
            box((s*1.49,-.11,z),(.174,6.33,.153),T)
        for j in range(5):
            y=-3.11+j*1.24
            p.beam((s*1.481,y,-.26),(s*1.481,y+.62,.412),.135,.146,P)
            p.beam((s*1.481,y+.62,.412),(s*1.481,y+1.24,-.26),.135,.146,P)
        for j in [-1,1]:
            box((1.619*s,1.258*j,.31),(.49,.768,.63),W,.065)
            box((1.871*s,1.258*j,.384),(.035,.627,.305),G)
            for h in range(4):box((1.897*s,1.258*j,.28+.069*h),(.034,.521,.026),T,.004)
            box((1.902*s,1.258*j,.08),(.033,.596,.057),O)
        for j in [-1,0,1]:
            y=j*2.51
            box((1.902*s,y,.759),(.732,1.344,.172),W,.054)
            for e in [-1,1]:
                p.beam((1.904*s,y+e*.611,.796),(1.904*s,y+e*.921,.489),.685,.116,P)
            box((2.261*s,y,.751),(.024,.922,.049),T,.008)
            box((2.274*s,y+.342,.754),(.022,.162,.049),O,.005)
            p.beam((1.346*s,y,.473),(1.939*s,y,.723),.189,.114,G)
        for j in [-1,1]:
            box((s*1.225,j*3.251,.344),(.569,.493,.468),W,.075)
            box((s*1.194,j*3.503,.356),(.55,.095,.309),B,.039)
            box((s*1.206,j*3.559,.405),(.401,.032,.064),L if j>0 else A,.011)
            box((s*1.071,j*3.557,.286),(.119,.024,.048),O)
            p.rod((s*.973,j*3.422,.026),(s*.973,j*3.681,.026),.089,O,n)
        box((s*1.278,2.785,.788),(.574,.664,.968),G,.094)
        box((s*1.278,2.803,1.058),(.621,.718,.423),W,.052)
        box((s*1.278,3.171,1.077),(.444,.045,.177),B,.018)
        for k in [-1,1]:p.rod((s*1.278+.109*k,3.174,1.077),(s*1.278+.109*k,3.215,1.077),.053,C if k>0 else T,n)
        p.rod((s*1.278,2.82,1.229),(s*1.278,2.82,1.493),.075,T,n)
        p.rod((s*1.278,2.82,1.45),(s*1.278,2.82,1.564),.153,D,n)
        p.rod((s*1.278,2.82,1.504),(s*1.278,2.82,1.531),.157,C,n)
        if fine:
            for y in (-2.5,0,2.5):
                for t in (-.32,.32):bolt((s*2.154,y+t,.846),Z)
    box((0,3.266,.429),(1.973,.454,.458),W,.051)
    box((0,3.067,.682),(1.791,.129,.062),T)
    vent(0,3.531,.056,1.453,.227)
    vent(0,-3.525,.079,1.388,.285,-1)
    box((0,-3.323,.435),(2.058,.417,.256),P)
    p.label('M U L E    /    0 1',(0,3.501,.446),-X,Z,.184,G)
    p.label('O D Y S S E Y',(0,-3.541,.436),X,Z,.135,G)
    p=part('Bogie','SUSPENSION')
    axial(p,X,(0,0,0),.23,.239,G,T)
    for j in [-1,1]:
        p.beam((-.516,j*.41,.362),(0,0,0),.142,.143,T)
        p.rod((-.447,j*.426,.428),(-.18,j*.16,.184),.099,G,n)
        p.rod((-.185,j*.164,.19),(-.037,0,.028),.055,T,n)
    p=part('Drive','DRIVES')
    tire(p,lod)
    for i in range(6):
        s=1 if i%2 else -1
        for k in ['Bogie','Drive']:rows.append((k+str(i),k,pieces[k].collection,(s*1.968,(1-i//2)*2.51,.77),0 if s>0 else 180))
    p=part('Turntable','HANDLER',(0,1.835,1.536))
    for j,(r,h,m) in enumerate([(.666,.18,T),(.575,.32,G),(.61,.36,O),(.562,.469,W)]):
        p.rod((0,0,[0,.18,.32,.36][j]),(0,0,h),r,m,n)
    for s in [-1,1]:
        box((.325*s,0,.576),(.176,.591,.512),T,.046)
    # Slewing elbow. Bind pose points aft over the load rails.
    for i,d in enumerate([2.85,2.7]):
        p=part('Reach' if i else 'Boom','HANDLER')
        form(p,[(0,.205,-.138,.172,.174),(.373,.239,-.169,.273,.192),(d-.38,.174,-.133,.158,.136),(d,.153,-.122,.116,.105)],W if not i else P)
        axial(p,X,(0,0,0),.232,.304,G,O)
        for s in [-1,1]:
            p.beam((s*.186,.237,-.12),(s*.134,d-.11,-.09),.073,.082,T)
            p.rod((s*.21,.23,-.136),(s*.176,1.69,-.115),.061,G,n)
            p.rod((s*.176,1.69,-.115),(s*.163,d-.192,-.114),.035,T,n)
            if fine:
                for j in range(4):box((s*.217,.668+.099*j,.122),(.046,.051,.162),O,.004)
        p.label('O D Y S S E Y' if i==0 else 'LIFT   /   24',(0,.893,.257),Y,-X,.132,G)
    p=part('Grapple','HANDLER')
    axial(p,X,(0,0,.296),.156,.214,T,W)
    box((0,0,.127),(.88,.774,.217),G,.041)
    for s in [-1,1]:
        box((s*.435,0,.089),(.103,.785,.135),O)
        for j in [-1,1]:box((s*.401,j*.325,.022),(.104,.121,.073),T)
    start=V((0,1.835,2.245))
    ang=[1.10,-.33]
    for k,d,a in zip(['Boom','Reach'],[2.85,2.7],ang):
        rows.append((k,k,'HANDLER',tuple(start),180))
        start+=V((0,-d*cos(a),d*sin(a)))
    rows.append(('Grapple','Grapple','HANDLER',tuple(start-Z*.296),0))
    p=part('Lock','HANDLER')
    box((0,0,0),(.161,1.26,.165),T)
    for j in [-1,1]:
        box((0,j*.572,.089),(.203,.156,.228),O)
        box((0,j*.583,.221),(.14,.092,.033),C)
    for s in [-1,1]:rows.append(('Lock'+str((s+1)//2),'Lock','HANDLER',(s*1.642,-.72,1.675),0))
    p=part('Crate','FREIGHT')
    box((0,0,.688),(1.42,2.281,1.346),W,.084)
    for s in [-1,1]:
        for j in [-1,1]:
            box((s*.647,j*1.072,.709),(.216,.228,1.401),T,.034)
            for z in (.088,1.319):box((s*.647,j*1.072,z),(.226,.242,.138),O)
        box((s*.712,0,.696),(.058,1.893,.876),P)
        box((s*.749,0,.951),(.04,1.793,.236),G)
        p.label('O D Y S S E Y    /    F R E I G H T',(s*.774,0,.952),s*Y,Z,.086,L)
        for j in range(5):box((s*.746,-.712+j*.354,.54),(.041,.266,.351),W)
        vent(0,s*1.142,.485,.87,.612,s)
        box((0,s*1.159,1.039),(1.052,.067,.145),O)
    box((0,0,1.369),(.991,1.108,.068),G)
    for j in [-1,1]:box((.399*j,0,1.395),(.096,.741,.044),T)
    return pieces,rows

def station(lod,pieces):
    n=(36,20,12,9)[lod]
    fine=lod<2
    def start(k):
        p=Tool(k,'INFRASTRUCTURE',lod,(0,0,0))
        pieces[k]=p
        return p
    def box(c,d,m=G,b=.026):p.box(c,d,m,b if fine else 0)
    def feet(x,y):
        for s in [-1,1]:
            for j in [-1,1]:
                p.rod((x*s,y*j,-.122),(x*s,y*j,.082),.273,G,n)
                p.rod((x*s,y*j,.034),(x*s,y*j,.412),.139,T,n)
                p.rod((x*s,y*j,.151),(x*s,y*j,.243),.164,O,n)
    for key in ['Habitat','Laboratory']:
        p=start(key)
        feet(1.681,2.072)
        form(p,[(-2.57,1.825,.247,2.882,1.597),(-2.21,2.031,.247,3.317,1.602),(2.214,2.031,.247,3.317,1.602),(2.57,1.825,.247,2.882,1.597)],W)
        for j in range(4):
            y=-2.207+j*1.472
            form(p,[(y-.065,2.068,.208,3.357,1.657),(y+.065,2.068,.208,3.357,1.657)],T)
        for s in [-1,1]:
            box((s*1.975,0,.615),(.271,4.709,.501),G)
            for y in [-1.46,0,1.46]:
                box((s*2.052,y,2.027),(.117,1.294,.733),G,.036)
                box((s*2.119,y,2.099),(.039,1.146,.45),S,.018)
                box((s*2.145,y,2.329),(.049,.995,.028),L)
                box((s*2.132,y,.57),(.088,1.315,.224),P)
            box((s*2.054,0,1.307),(.069,4.319,.079),O)
            box((s*1.428,2.593,1.252),(.303,.107,1.872),G)
            box((s*1.428,2.649,1.758),(.053,.028,.711),C)
        box((0,2.645,1.389),(1.983,.265,2.33),G,.092)
        box((0,2.789,1.376),(1.724,.064,2.131),T)
        box((0,2.845,1.412),(1.537,.097,1.919),P)
        box((0,2.898,1.882),(.993,.037,.351),S)
        p.label('HAB   /   01' if key=='Habitat' else 'GEOLOGY',(0,2.9,1.308),-X,Z,.189,G)
        for i in range(3):box((0,2.91+.221*i,.298-.11*i),(1.916,.316,.153),T)
        box((0,0,3.377),(2.271,3.788,.214),P)
        if key=='Laboratory':
            for s in [-1,1]:
                p.rod((s*.558,0,3.394),(s*.558,0,3.674),.452,T,n)
                p.rod((s*.558,0,3.651),(s*.558,0,3.736),.341,C,n)
    p=start('Power')
    feet(1.26,1.07)
    box((0,0,.393),(3.237,2.652,.331),T)
    for j in range(4):
        x=-1.144+j*.763
        box((x,0,1.403),(.717,2.324,1.733),P,.082)
        for s in [-1,1]:
            box((x,1.171*s,1.401),(.604,.134,1.236),G)
            for i in range(8):box((x,1.249*s,1.067+i*.091),(.486,.053,.038),T,.008)
            box((x,1.249*s,1.939),(.451,.045,.054),C)
        box((x,0,2.281),(.354,2.032,.128),T)
    for s in [-1,1]:
        box((s*1.583,0,1.349),(.135,2.411,1.992),W)
        box((s*1.655,0,1.78),(.052,2.302,.127),O)
        p.label('P O W E R',(s*1.658,0,1.34),s*Y,Z,.227,G)
    p=start('Relay')
    feet(1.136,.89)
    box((0,0,.583),(2.827,2.206,.782),W,.123)
    for s in [-1,1]:
        box((s*.961,0,.618),(.241,2.259,.93),G)
        p.beam((s*1.194,0,.932),(0,0,2.072),.119,.117,T)
    for z,h,r,m in [(.917,1.231,.527,T),(1.232,2.737,.259,W),(2.734,3.892,.144,T),(3.899,4.168,.297,G),(4.167,4.248,.205,C)]:
        p.rod((0,0,z),(0,0,h),r,m,n)
    d=V((.0,.819,.574));o=V((0,.424,3.021))
    for j in range(7):
        a=j/7;b=a+1/7
        p.rod(o+d*(a*a*.538),o+d*(b*b*.538),max(.01,1.44*a),P if j<6 else W,n,1.44*b)
    for s in [-1,1]:p.rod(o+X*(s*1.319)+d*.512,o+d*1.127,.031,T,10)
    p.rod(o+d*.986,o+d*1.211,.119,O,n)
    p=start('Array')
    feet(1.077,.718)
    box((0,0,.381),(2.637,1.967,.267),G)
    axial(p,X,(0,0,1.402),.242,.561,T,O)
    p.rod((0,0,.426),(0,0,1.384),.177,P,n)
    p=start('Wing')
    box((1.522,0,0),(3.051,2.6,.117),T)
    for i in range(3):
        for j in range(4):
            box((.533+i*.992,-.963+j*.642,.067),(.951,.605,.046),S,.009)
    if fine:
        for j in range(1,32):box((1.517,-1.29+.081*j,.091),(2.947,.006,.004),T,0)
    p=start('Store')
    feet(1.77,1.265)
    for z in (.347,1.377,2.505):box((0,0,z),(3.997,2.853,.163),G)
    for s in [-1,1]:
        for j in [-1,1]:box((s*1.953,j*1.343,1.453),(.185,.185,2.33),T)
    for i in range(3):
        for j in range(2):
            x=(i-1)*1.208;z=.893+1.023*j
            box((x,0,z),(1.12,2.526,.843),P,.058)
            for s in [-1,1]:
                box((x,s*1.27,z+.12),(.799,.071,.139),G)
                box((x+.34,s*1.28,z),(.114,.079,.806),O)
    p=start('Pad')
    box((0,0,.037),(10.46,10.536,.074),D)
    for s in [-1,1]:
        box((s*3.652,0,.076),(.128,9.61,.007),P)
        for j in [-1,1]:
            box((s*4.472,j*4.377,.085),(.39,1.343,.025),O)
            box((s*4.478,j*3.323,.101),(.066,.672,.04),C)
        for j in range(9):box((s*2.06,(j-4)*1.111,.08),(2.264,1.083,.01),G)
    p.label('S E R V I C E',(0,0,.085),X,Y,.375,P)
    p=start('Garage')
    for s in [-1,1]:
        box((s*5.351,0,.302),(.632,10.412,.574),G)
        for j in [-1,0,1]:
            y=j*4.848
            box((s*5.332,y,2.835),(.487,.562,5.534),P)
            box((s*5.074,y,2.013),(.091,.395,2.442),T)
            box((s*5.023,y,2.229),(.048,.152,.872),C)
            p.beam((s*5.349,y,4.224),(s*4.158,y,5.757),.326,.52,T)
            box((s*2.668,y,5.773),(5.449,.443,.338),G)
            box((s*2.801,y,5.604),(2.764,.156,.056),L)
        for y in [-2.47,2.47]:
            box((s*5.34,y,1.55),(.769,2.572,2.375),W,.101)
            box((s*4.941,y,1.481),(.11,2.289,1.773),D)
            box((s*4.862,y,1.906),(.077,1.699,.263),O)
    box((0,0,6.017),(11.31,10.544,.221),W)
    for i in range(5):box((0,(i-2)*2.1,6.151),(10.43,.053,.113),T)
    p=start('Console')
    box((0,0,.12),(2.991,1.282,.227),G)
    box((0,0,.532),(2.691,.873,.887),P,.091)
    box((0,0,1.037),(3.087,1.341,.177),T,.048)
    box((0,.059,1.156),(2.844,1.166,.081),S)
    for s in [-1,1]:box((s*1.414,0,1.189),(.054,1.034,.067),C)
    for j in range(7):ring(p,(0,0,1.209),Z,.06+j*.065,.066+j*.065,.006,T if j%2 else C,n)
    p.label('S U R F A C E     /     0 1',(0,-.445,.567),X,Z,.124,G)
    p=start('Basalt')
    rng=random.Random(33)
    sides=(14,11,8,6)[lod]
    pts=[];faces=[]
    for j,(r,z) in enumerate([(.75,-.52),(1,-.21),(.917,.213),(.553,.49)]):
        for i in range(sides):
            a=2*pi*i/sides
            h=r*rng.uniform(.452,.568)
            pts.append((h*cos(a)+.13*z,h*sin(a),z+rng.uniform(-.071,.064)))
            if j:
                k=j*sides+i;q=j*sides+(i+1)%sides
                faces.append((k-sides,q-sides,q,k))
    faces.extend([tuple(range(sides)),tuple(range(3*sides,4*sides))])
    p.solid(pts,faces,D)

    # Rail-compatible field maintenance cases. Same bolt pattern and pivot frame as
    # the original geology cassette on each chassis, with clearance for the roof slide.
    for scout in (False,True):
        p=start('SpiderFieldKit' if scout else 'NomadFieldKit')
        y,z=(-1.563,1.075+.71) if scout else (-.137,.024)
        box((0,y,z),(2.01,.422,1.307),G,.074)
        for s in [-1,1]:
            box((s*.947,y-.16,z),(.129,.28,1.311),T,.033)
            box((s*.937,y-.312,z+.287),(.081,.035,.307),O,.008)
            box((s*.937,y-.312,z-.368),(.082,.035,.131),L,.008)
            for j in range(3):
                h=z+.375-j*.399
                box((s*.431,y-.226,h),(.809,.159,.362),P if j else W,.032)
                box((s*.431,y-.312,h+.041),(.455,.023,.116),D,.015)
                box((s*.431,y-.329,h+.056),(.361,.021,.043),T,.008)
                box((s*.72,y-.315,h),(.061,.037,.198),O,.01)
                if fine and not j:
                    p.label('F I E L D    /    0'+str(1 if s<0 else 2),(s*.431,y-.31,h-.081),X,Z,.052,G)
        if scout:
            box((0,y,z+.743),(1.936,.445,.148),T,.022)
            box((0,y,z+.836),(1.299,.396,.068),D,.012)
            for s in [-1,1]:
                for a in [-.151,.151]:p.rod((s*.515,y+a,z+.863),(s*.515,y+a,z+.91),.051,O,n)

    # Fractured lava walls. Repeatable strata and fissures share their silhouette across LODs.
    p=start('LavaFlow')
    seg=(51,35,19,12)[lod]
    rings=(23,16,9,6)[lod]
    pts=[];faces=[]
    for j in range(rings+1):
        v=j/rings
        for i in range(seg):
            a=2*pi*i/seg
            q=a+.04*sin(a*9+v*7)+.017*cos(a*13-v*17)
            h=-.52+1.04*v+.028*sin(q*3-v)+.018*sin(q*11+v*8)
            r=.483-.29*abs(v-.45)**2+.036*sin(5*q)+.027*sin(11*q-3*v)
            r+=.018*sin(8*v*pi+sin(q*2))-.038*abs(cos(15*q+v))**10+.012*cos(29*q-21*v)
            pts.append((cos(q)*r+.067*h,sin(q)*r,h))
            if j:
                a0=(j-1)*seg+i;b0=(j-1)*seg+(i+1)%seg
                faces.extend([(a0,b0,a0+seg),(b0,b0+seg,a0+seg)])
    faces.extend([tuple(reversed(range(seg))),tuple(range(rings*seg,(rings+1)*seg))])
    p.solid(pts,faces,D,True)

    # Four-sided terrain patch with falling skirts to overlap adjacent foothills.
    p=start('Escarpment')
    count=(111,77,44,24)[lod]
    pts=[];faces=[]
    for j in range(count+1):
        y=j/count-.5
        for i in range(count+1):
            x=i/count-.5
            a=x+.044*sin(13*y+4*x)+.023*sin(26*x-18*y)
            b=y+.039*cos(x*11+y*3)-.015*sin(y*23+x*15)
            z=0
            for k in range(6):
                freq=2**k
                z+=(.89-abs(cos(8*a*freq+sin(b*7*freq))*sin(6*b*freq+a*3*freq)))*.43/(freq**.89)
            t=max(0,1-4*x*x)*max(0,1-4*y*y)
            pts.append((x,y,.92*t*(z+.19)-.073))
            if i and j:
                k=j*(count+1)+i
                faces.extend([(k-count-2,k-count-1,k-1),(k-1,k-count-1,k)])
    p.solid(pts,faces,D,True)
