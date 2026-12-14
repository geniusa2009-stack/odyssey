"""Flagship extensions to the expedition tooling. Metres in G3 coordinates."""
from expedition import *
import expedition as g3

parent_parts=tuple('Tread%d'%i for i in range(4))

class Panel(Part3):
    def label(self,txt,c,r,u,size,m,*args,**kw):
        if self.lod>1:return
        if self.name=='PortHatch' and txt.startswith('O D Y'):txt='O D Y S S E Y    /    0 4'
        if self.name=='Coachwork' and 'POWER' in txt:txt='POWER    /    04'
        if self.name=='BayLid' and 'D R O N E' in txt:txt='SURVEY    /    04'
        if self.name=='FlightDeck' and abs(c[1]-1.819)<.0001 and txt in ('PWR','PARK','REV','CRAWL','LAMP','SOS'):return
        super().label(txt,c,r,u,size,m,*args,**kw)
    def box(self,c,size,m,*args,**kw):
        if self.lod>=2:
            if self.name=='Lab' and (min(size)<.024 or (c[0]==.762 and c[2]<1.8)):return
            if self.name=='FlightDeck' and c[2]<1.02 and min(size)<.015:return
        super().box(c,size,m,*args,**kw)

def visor(p,g,lod):
    hero=lod<2
    # The sill lifts outboard over the spring turrets. Both corner cells lean
    # into the roof spar, with a second bonded bead behind the outer gasket.
    def frame(w,y,z,kick):
        return [(x,a,h+kick*(abs(x)/w)**3) for x,a,h in bow(w,y,z,lod)]
    def wall(v):return -V((v.x*.89,max(.05,v.y-2.015),0)).normalized()
    def skin(stations,m,thick):
        # The wheel sweeps inboard under compression. Draw in the skin below the overhang.
        def relief(v):
            x,y,z=v
            envelope=1.17+max(0,z-1.33)*.53+max(0,z-1.62)*2.70+max(0,y-2.708)*.63
            return (max(-envelope,min(x,envelope)),y,z)
        strip(p,[[relief(v) for v in frame(*r)] for r in stations],m,lambda v:wall(v)*thick)
    sill=(1.593,3.078,1.70,.157)
    skin([(1.182,3.058,1.085,0),(1.23,3.18,1.154,0),(1.282,3.238,1.251,.025)],G,.085)
    skin([(1.262,3.229,1.242,.024),(1.363,3.221,1.335,.059),(1.474,3.172,1.485,.13)],W,.106)
    skin([(1.474,3.172,1.483,.13),(1.55,3.125,1.591,.158),(1.589,3.091,1.655,.163)],G,.078)
    skin([(1.588,3.092,1.65,.163),sill],B,.081)
    rows=[sill,(1.59,3.014,1.971,.114),(1.552,2.874,2.337,.04),
          (1.496,2.658,2.636,.01),(1.411,2.348,2.889,0),(1.349,2.086,3.003,.012)]
    if lod>=2:rows.pop(1)
    lines=[frame(*r) for r in rows]
    strip(g,lines,'Glass',lambda v:wall(v)*.014)
    skin([rows[-1],(1.343,2.011,3.065,.012)],G,.076)
    if hero:
        p.label('O D Y S S E Y',(0,3.17,1.551),-X,Z,.083,W)
        p.label('N  O  M  A  D     /     0  4',(0,3.227,1.359),-X,Z,.052,G)
    # Width and seal line share the windscreen tool, so corner and side windows meet.
    for s in (-1,1):
        edge=[v[-1 if s==1 else 0] for v in lines]
        aft=[(s*(1.587-.156*((z-1.857)/1.158)),.165,z) for x,y,z in edge]
        strip(g,[[a,b] for a,b in zip(aft,edge)],'Glass',(-s*.015,0,0))
        for row in (edge,aft):
            contour(p,row,.061,.075,G)
            if hero:contour(p,[(x+s*.03,y,z) for x,y,z in row],.017,.018,B)
        # Forked load path beside the access ring, clear of the sight line and seat.
        side(p,s,[(.149,1.819),(.228,1.819),(.561,3.018),(.148,3.044)],1.365,1.544,G)
        side(p,s,[(.152,1.816),(.186,1.816),(.427,3.013),(.152,3.013)],1.511,1.581,W)
        contour(p,[edge[0],aft[0]],.067,.072,G)
        p.box((s*1.15,1.36,1.389),(.102,2.392,.805),D,.03)
        p.box((s*1.344,1.26,1.807),(.502,2.185,.065),G,.025)
        p.box((s*1.38,.172,1.949),(.244,.112,1.99),G,.023)
        p.box((s*1.144,-1.882,1.382),(.102,1.773,.788),D,.024)
        # Dark sensor ribbon wraps under the glass. Same rail houses the bent DRL.
        rail=[(s*x,y+.018,z) for x,y,z in frame(1.545,3.151,1.567,.154) if x>=.385 and x<=1.33]
        if len(rail)>1:
            strip(p,[rail,[(x,y,z+.028) for x,y,z in rail]],L,(-s*.025,-.055,0))
            x,y,z=rail[0]
            p.beam((x,y,z+.016),(x+s*.079,y-.003,z-.041),.023,.027,L)
        p.box((s*.59,3.171,1.52),(.298,.092,.108),G,.022)
        for i in range(2 if hero else 1):
            center=V((s*(.529+.117*i),3.213,1.518))
            p.rod(center,center+.015*Y,.042,T,14 if hero else 7)
            p.rod(center+.015*Y,center+.021*Y,.034,S,14 if hero else 7)
        # Exposed towing eyes above replaceable lower runners.
        p.box((s*.768,3.083,1.053),(.379,.194,.19),G,.047)
        p.box((s*.768,3.166,1.069),(.263,.074,.107),T,.031)
        p.box((s*.768,3.207,1.071),(.162,.024,.055),B,.009)
        if hero:
            p.box((s*.881,3.204,1.065),(.021,.013,.071),O,.003)
            for h in (-1,1):p.rod((s*(.768+.147*h),3.172,1.075),(s*(.768+.147*h),3.19,1.075),.012,T,8)
        # Between the wheels the recessed disconnect has a rotary isolation dog.
        side(p,s,[(.143,.96),(.916,.96),(1.119,1.426),(1.251,1.81),(.148,1.81)],1.113,1.558,G)
        side(p,s,[(.205,1.068),(.836,1.068),(1.057,1.555),(1.028,1.743),(.205,1.743)],1.535,1.591,W)
        for r,x,m in ((.142,1.609,G),(.107,1.621,T),(.075,1.63,B)):
            p.rod((s*1.588,.72,1.39),(s*x,.72,1.39),r,m,20 if hero else 9)
        p.box((s*1.636,.72,1.39),(.046,.116,.033),O,.007)
        if hero:p.label('DC   /   ISO',(s*1.594,.697,1.176),s*Y,Z,.041,G)

def canopy(p,lod):
    hero=lod<2
    # Variable section roof. A rising rear cap protects the bay hinges and carries
    # the phased array, between two thin, replaceable heat rejection panels.
    lid(p,[(2.978,1.397,2.184,-2.786),(3.057,1.517,2.046,-2.939),(3.112,1.525,1.993,-2.952)],G)
    lid(p,[(3.103,1.516,2.01,-2.946),(3.148,1.56,1.935,-3.158),(3.219,1.489,1.661,-3.133),(3.244,1.418,1.274,-3.086)],W)
    lid(p,[(3.213,1.369,1.193,-3.023),(3.329,1.316,.162,-2.922),(3.433,1.21,-.672,-2.736)],G)
    lid(p,[(3.385,1.202,-.443,-2.775),(3.446,1.165,-.617,-2.714),(3.48,1.039,-.83,-2.472)],P)
    p.box((0,1.688,3.185),(1.065,.22,.117),G,.045)
    p.box((0,1.805,3.177),(.916,.02,.061),S,.009)
    for s in (-1,1):
        p.box((s*.794,.723,3.267),(.499,.926,.068),D,.023)
        if hero:
            for i in range(11):
                p.box((s*.794,.305+i*.083,3.301),(.454,.018,.011),T,.003)
        p.box((s*1.169,-2.15,3.404),(.144,.316,.071),G,.022)
        p.box((s*1.169,-2.15,3.451),(.092,.241,.027),A,.009)
        # Instruments along the eaves share a dark bonded cover.
        p.box((s*1.453,-.27,3.049),(.146,3.568,.086),G,.018)
        for y in (.626,-1.589):
            p.box((s*1.521,y,3.054),(.059,.367,.076),S,.013)
            if hero:p.rod((s*1.54,y,3.05),(s*1.561,y,3.044),.028,T,12)
        p.box((s*1.477,PORT,3.121),(.217,1.315,.148),W,.037)
        p.box((s*1.59,PORT,3.137),(.039,.769,.033),L,.009)
        # Rear load arch slopes away from the door. The fluted inset is serviceable from the side.
        side(p,s,[(-2.898,1.8),(-1.045,1.8),(-1.045,3.091),(-2.324,3.177),(-2.898,2.911)],1.16,1.545,G)
        p.box((s*1.332,-1.122,1.418),(.396,.164,.942),G,.039)
        side(p,s,[(-2.858,1.886),(-1.058,1.886),(-1.058,3.071),(-2.466,3.109),(-2.858,2.942)],1.528,1.597,W)
        side(p,s,[(-2.842,2.172),(-2.41,2.172),(-1.764,3.105),(-2.476,3.117),(-2.842,2.945)],1.573,1.626,G)
        side(p,s,[(-2.804,2.271),(-2.483,2.271),(-1.99,2.978),(-2.467,2.978),(-2.804,2.875)],1.611,1.647,D)
        for i in range(11 if hero else 4):
            a=i/(10 if hero else 3)
            p.box((s*1.654,-2.638+.217*a,2.307+.56*a),(.028,.231+.359*a,.023 if hero else .061),T,.006)
        if hero:
            p.label('0 4',(s*1.6,-1.46,2.618),s*Y,Z,.263,G)
            p.label('L O N G   R A N G E',(s*1.6,-1.467,2.438),s*Y,Z,.041,G)
            for y,z in ((-2.711,2.054),(-1.16,2.054),(-1.16,2.962)):
                p.rod((s*1.585,y,z),(s*1.607,y,z),.012,T,9)
        # A continuous service stripe locates the ceramic cassette release at the shallow end.
        side(p,s,[(-2.751,1.934),(-1.103,1.934),(-1.103,2.042),(-2.751,2.042)],1.584,1.622,G)
        if hero:
            p.box((s*1.629,-1.49,1.986),(.023,.395,.037),T,.007)
            p.box((s*1.642,-1.687,1.986),(.017,.043,.049),O,.004)
        # Shoulder tie and corner lamp guard lead into the payload bay.
        p.beam((s*1.505,-2.83,2.822),(s*1.114,-3.177,2.104),.185,.158,G)
        p.beam((s*1.565,-2.856,2.846),(s*1.145,-3.234,2.133),.067,.041,A)

def running4(p,w,a,d,lod,hardware,keys):
    hero=lod<2
    # Stock lower arms and variable length actuators use the exact G3 mesh,
    # including each local shaft axis. A sleeve protects the moving wiper.
    for module,obj in [(a,'Wishbone0'),(d,'Strut0')]:
        receive(module,hardware[obj],Matrix.Identity(4),keys)
    if hero:
        d.lathe((0,0,0),X,[(.019,.09),(.033,.098),(.214,.098),(.241,.089)],G,18)
        d.rod(.072*X,.088*X,.101,T,20)
        for v in (-.115,.115):
            a.rod((.523,0,v-.039),(.523,0,v+.039),.104,G,16)
        a.box((.291,0,-.158),(.36,.272,.042),T,.013)
    # Wide folded shoulder panels terminate above the bump stops. The buttress
    # at each end carries a recessed work light and protects the service edge.
    for s in (-1,1):
        for f in (-1,1):
            c=Y*(f*AXLE)+Z*R
            def section(x,r,cap,lo=20,hi=183):
                return [c+X*(x*s)+Y*(f*r*cos(t*DEG))+Z*min(cap,r*sin(t*DEG)) for t in arc(lo,hi,(25,17,9,6)[lod])]
            def inside(v):return -.038*V((0,v.y-f*AXLE,v.z-R)).normalized()
            strip(p,[section(1.112,1.026,1.039),section(2.107,1.032,1.042),section(2.151,.971,.974)],G,inside)
            # Broad, folded arches double as standing service platforms. A flat
            # crown and tapered returns replace the exposed round G3 mudguard.
            def crown(x,r,top,heel):
                yz=[(1.013,.612),(.971,.742),(.698,1.029),(.55,top-.043),(.481,top),
                    (-.472,top),(-.575,top-.042),(-.892,.819),(-1.034,.507),(-1.05,heel)]
                return [c+X*(s*x)+Y*(f*y*r)+Z*z for y,z in yz]
            top=1.131 if f>0 else 1.173
            strip(p,[crown(1.608,1.,top-.041,.128),crown(1.971,1.035,top,.13),
                     crown(2.092,1.011,top-.04,.112),crown(2.119,.994,top-.065,.11)],W,(-s*.004,0,-.073))
            rim=crown(2.119,.994,top-.065,.11)
            angles=(30,38,52,61,65,115,120,140,158,174)
            lip=[c+X*(s*2.133)+Y*(f*1.012*cos(deg*DEG))+Z*(1.012*sin(deg*DEG)) for deg in angles]
            strip(p,[rim,lip],W,(-s*.071,0,0))
            if hero:
                strip(p,[section(2.151,1.008,1.007,25,163),section(2.163,.989,.99,25,163)],T,(-s*.02,0,0))
                p.box(c+X*(s*2.13)+Z*(top-.108),(.034,.758,.069),G,.016)
                for k in (-1,1):
                    v=c+X*(s*2.119)+Y*(.403*k)+Z*(top-.116)
                    p.rod(v,v+.021*s*X,.014,T,8)
                p.box(c+X*(s*2.15)+Y*(f*.228)+Z*(top-.108),(.018,.21,.025),O,.004)
                for i in (-1,1):
                    p.box(c+X*(s*1.816)+Y*(i*.235)+Z*(top-.006),(.296,.287,.021),G,.008)
                    for j in (-1,0,1):
                        p.box(c+X*(s*1.816)+Y*(i*.235+.067*j)+Z*(top+.006),(.229,.014,.006),T,.002)
            # Recessed terrain lamps, aimed down and outboard.
            o=c+X*(s*1.726)+Y*(1.0*f)+Z*.476
            b=(X,Y*.966+Z*(.259*f),Z*.966-Y*(.259*f))
            p.box(o,(.837,.213,.32),G,.059,b)
            p.box(o+.108*f*Y+.031*Z,(.718,.045,.221),B,.02,b)
            for j in range(2 if hero else 1):
                v=o+X*(s*(.177-.126*j))+Y*(f*.126)+.027*Z
                p.rod(v,v+.028*f*Y,.058,T,16 if hero else 8)
                p.rod(v+.027*f*Y,v+.035*f*Y,.043,L,16 if hero else 8)
            p.box(o+f*.112*Y+.127*Z,(.669,.026,.031),L if f>0 else A,.007,b)
            p.box(o+s*.315*X+.142*f*Y+.018*Z,(.037,.032,.219),L if f>0 else A,.008,b)
            p.box(o-s*.156*X+f*.149*Y-.013*Z,(.202,.022,.053),S,.009,b)
            p.box(c+s*1.83*X-f*.982*Y,(.548,.061,.353),B,.012)
            if hero:p.box(c+s*2.112*X-f*.981*Y+.071*Z,(.022,.085,.196),T,.009)
        # Spanning shield around the common battery pan, replaceable ski and cross-bearers.
        p.box((s*.774,-.015,.489),(.145,4.942,.117),T,.028)
        if hero:
            for i in range(3):
                y=-1.435+1.433*i
                p.box((s*.405,y,.503),(.737,1.39,.105),G,.023)
                for t in (-1,1):
                    p.rod((s*.649,y+t*.573,.471),(s*.649,y+t*.573,.439),.027,T,8)
    # Compliant radial wheel. Two offset rows of tapered leaves couple the
    # tread hoops to a sealed torque drum. Retain the 790 mm rolling radius.
    n=(56,36,20,12)[lod]
    q=(32,24,16,12)[lod]
    shoulder=[(-.135,.616),(-.141,.689),(-.094,.75),(.201,.75),(.269,.707),(.247,.615)]
    w.lathe((0,0,0),X,shoulder,B,n,True)
    w.lathe((0,0,0),X,[(-.17,.296),(-.098,.416),(.184,.44),(.229,.414),(.229,.294)],G,n,True)
    w.lathe((0,0,0),X,[(-.198,.161),(-.084,.329),(.183,.353),(.249,.259),(.267,.197)],T,n)
    ring(w,X*.247,X,.321,.405,.036,W,n)
    w.rod(X*.221,X*.281,.245,G,n)
    w.rod(X*.281,X*.305,.131,T,n//2)
    if hero:
        ring(w,X*.245,X,.601,.636,.032,T,n)
        ring(w,X*.267,X,.65,.679,.017,G,n)
        ring(w,X*.277,X,.169,.183,.018,T,n)
        ring(w,-.112*X,X,.604,.635,.029,G,n)
        w.rod(X*.303,X*.313,.109,B,30)
        w.label('0 4',X*.315,Y,Z,.074,W)
    for k in range(q):
        u=Y*cos(2*pi*k/q)+Z*sin(2*pi*k/q)
        t=X.cross(u)
        if hero:
            for side in (-1,1):
                angle=side*.32*(-1 if k%2 else 1)
                w.box(.766*u+(.056+.102*side)*X,(.217,.084 if not lod else .112,.048),G,.007,
                    (X*cos(angle)+t*sin(angle),t*cos(angle)-X*sin(angle),u))
            # Folded spring leaves. Half a pitch separates the two load paths.
            leaf=[(.404,-.022),(.458,-.044),(.537,-.014),(.618,.049),(.621,.071),(.527,.012),(.459,-.017),(.412,.004)]
            for x0,x1,flip in [(.081,.216,1),(-.089,.056,-1)] if not lod else [(-.06,.197,1)]:
                pts=[u*r+flip*t*e for r,e in leaf]
                w.prism([v+x0*X for v in pts],[v+x1*X for v in pts],T)
            if k%2==0:w.box(.696*u+.261*X,(.045,.115,.094),G,.009,(X,t,u))
        else:
            w.box(.766*u+.055*X,(.394,.152 if lod==2 else .182,.048),G,0,(X,t,u))
            w.beam(.401*u+.144*X-.053*t,.627*u+.149*X+.074*t,.045,.126,T,X)
    # Quarter turn covers sit behind the free-standing hub shroud.
    for k in range(8):
        u=cos(k*pi/4)*Y+sin(k*pi/4)*Z
        t=X.cross(u)
        outline=[.194*u-.044*t,.34*u-.122*t,.382*u-.043*t,.353*u+.072*t,.237*u+.058*t]
        w.prism([.226*X+v for v in outline],[.263*X+v for v in outline],W)
        if hero:
            w.rod(u*.216+X*.258,u*.216+X*.291,.018,T,10)
            w.rod(u*.362+X*.258,u*.362+X*.273,.014,G,9)
            w.box(u*.303+X*.262,(.011,.05,.019),G,.003,(X,u,t))

def instruments(p,lod):
    hero=lod<2
    # Anti-glare brow sweeps to the outer handholds. Keep the compression rail
    # below both eye lines. All six glove switches use the original centres.
    p.box((0,2.475,1.568),(2.248,.874,.269),G,.051)
    p.box((0,2.197,1.744),(2.223,.426,.167),D,.044)
    p.box((0,2.481,1.739),(2.194,.758,.079),G,.021)
    p.box((0,2.084,1.79),(2.179,.214,.093),T,.019)
    for s in (-1,1):
        p.box((s*1.354,1.456,1.853),(.467,1.762,.077),G,.028)
        p.box((s*1.343,1.328,1.902),(.389,.923,.046),P,.017)
        p.box((s*1.344,1.291,1.931),(.32,.696,.024),D,.009)
        p.box((s*1.202,1.599,1.932),(.051,.778,.076),B,.019)
        p.beam((s*1.09,1.722,1.786),(s*1.048,2.134,2.044),.054,.082,G)
        p.box((s*.733,1.021,1.037),(.606,.591,.059),T,.012)
        p.box((s*.733,.739,1.067),(.287,.058,.018),L,.004)
        x=.76+s*.315
        p.rod((x,1.266,1.735),(x,1.58,1.735),.033,B,12)
        for y in (1.29,1.56):p.rod((x,y,1.655),(x,y,1.741),.024,T,10)
        if hero:
            for y in (1.049,1.527):
                p.rod((s*1.375,y,1.931),(s*1.375,y,1.995),.024,T,12)
            p.rod((s*1.375,1.052,1.997),(s*1.375,1.526,1.997),.026,G,14)
            for i in range(7):
                p.box((s*1.28,1.51+i*.035,1.948),(.085,.015,.012),T,.003)
            p.box((s*.746,1.932,1.789),(.662,.162,.034),G,.008)
    # Three shallow instrument cassettes sit on a folded beam, tilted toward the eyes.
    # Graphics here are the etched route reference and dial scales, data is on the live HUD.
    up=V((0,.402,.916)).normalized()
    for k,(x,y,z,angle,w) in enumerate([(-.741,2.042,1.904,3,.668),(-.056,1.998,1.904,-14,.63),(.657,2.030,1.905,6,.733)]):
        o=V((x,y,z))
        rot=Matrix.Rotation(DEG*angle,3,'Z')
        r=rot@X;u=rot@up;n=r.cross(u)
        matrix=(r,-n,u)
        def rect(x,y,z,w,h,d,m,b=.001):
            p.box(o+x*r+y*u+z*n,(w,d,h),m,b,matrix)
        def txt(t,x,y,h,m=L):p.label(t,o+x*r+y*u+.078*n,r,u,h,m)
        def path(points,m,weight=.0014,depth=.073,closed=False):
            # A connected, flat ribbon keeps the scales sharp at low triangle cost.
            pts=[V((a,b)) for a,b in points]; verts=[]
            for i,v in enumerate(pts):
                tangent=(pts[(i+1)%len(pts) if closed else min(i+1,len(pts)-1)]-pts[i-1 if closed else max(0,i-1)]).normalized()
                delta=V((-tangent.y,tangent.x))*weight*.5
                for sign in (1,-1):
                    q=v+delta*sign
                    verts.append(o+q.x*r+q.y*u+depth*n)
            faces=[]
            for i in range(len(pts) if closed else len(pts)-1):
                j=2*((i+1)%len(pts))
                faces.append((i*2,i*2+1,j+1,j))
            p.solid(verts,faces,m)
        def dial(x,y,rad,start,end,mat,weight):
            path([(x+rad*cos(a*DEG),y+rad*sin(a*DEG)) for a in arc(start,end,36 if not lod else 21)],mat,weight,.074 if mat==T else .075)
        rect(0,0,-.013,w,.35,.136,G,.027)
        rect(0,0,.053,w-.016,.327,.017,T,.008)
        rect(0,0,.062,w-.024,.321,.011,B,.005)
        rect(0,0,.067,w-.067,.287,.009,S,.004)
        rect(0,.17,.016,w+.004,.021,.193,B,.007)
        rect(0,.17,.113,w-.046,.005,.004,T)
        if not hero:continue
        for s in (-1,1):
            for j in (-1,0,1):
                rect(s*(w/2-.023),j*.072,.074,.016,.044,.021,T,.004)
                rect(s*(w/2-.023),j*.072,.086,.009,.023,.004,G)
        path([(-w*.5+.044,.095),(w*.5-.044,.095)],T,.002)
        if k==0:
            txt('01    TRAVERSE',-.202,.119,.023)
            txt('NORTH   UP',.21,.118,.016,C)
            # Contour reference, bearing rose, interval scale and surveyed traverse.
            for j in range(14 if not lod else 9):
                phi=j*.41
                curve=[]
                for i in range(40):
                    a=i*pi/20;h=.014+.0082*j
                    curve.append((-.111+h*(1.07*cos(a)+.24*sin(3*a)+.115*cos(6*a+phi)),
                                -.018+h*(.77*sin(a)+.093*sin(4*a+phi))))
                path(curve,T if j%4 else P,.00135 if j%4 else .00165,.0724+j*.000028,True)
            route=[(-.284,.058),(-.175,.035),(-.144,-.012),(-.085,-.062),(-.03,-.074),(.021,-.041),(.05,.041)]
            path(route,O,.006,.076)
            for x0,y0 in route[::2]:
                p.rod(o+r*x0+u*y0+.076*n,o+r*x0+u*y0+.0788*n,.006,L,10)
            dial(.182,-.02,.077,0,360,C,.003)
            for j in range(24):
                a=j*pi/12
                path([(.182+h*cos(a),-.02+h*sin(a)) for h in (.066 if j%3 else .057,.071)],P,.002)
            path([(.151,-.052),(.189,.031),(.204,-.049),(.184,-.031),(.151,-.052)],L,.004,.076)
            txt('N',.182,.067,.017)
            txt('HDG',.182,-.116,.014,C)
        elif k==1:
            txt('02    VEHICLE',-.166,.119,.023)
            txt('ENERGY',.182,.119,.017,C)
            for xx,name in [(-.166,'BUS'),(.028,'CAB'),(.175,'TEMP')]:
                radius=.071 if xx<0 else .056
                dial(xx,.004,radius,-43,224,T,.011)
                dial(xx,.004,radius,24,223,C,.006)
                dial(xx,.004,radius,-42,-18,O,.006)
                for a in arc(-43,224,14):
                    path([(xx+rad*cos(a*DEG),.004+rad*sin(a*DEG)) for rad in (radius-.019,radius-.011)],P,.002)
                txt(name,xx,-.004,.02)
            txt('DRIVE',-.168,-.067,.014,C)
            txt('PRESSURE',.023,-.072,.014)
            txt('THERMAL',.174,-.072,.014)
        else:
            txt('03    MISSION',-.207,.119,.021)
            txt('SURVEY   LINK',.21,.119,.018,C)
            for i,name in enumerate(('SCIENCE','DRONE','COMMS')):
                y0=.046-.064*i
                txt(name,.059,y0,.017)
                for j in range(9-i):
                    rect(.142+j*.017,y0,.075,.011,.017,.0015,C if j<6 else T,0)
            for s in (-1,1):
                for j in (-1,1):
                    rect(-.178+s*.069,-.02+.061*j,.075,.024,.041,.002,C,0)
                    rect(-.178+s*.046,-.02+.061*j,.075,.033,.004,.002,L,0)
            rect(-.178,-.02,.075,.059,.159,.002,T,0)
    # Hooded physical keys. The second bank above the first is within the reach envelope.
    for xc,labels,step in ((-.6965,('PWR','PARK','REV','MODE','LAMP','STOP'),.111),(-.175,('COM','MAN','4WS'),.098),(.663,('BAY','DOCK','CAB'),.098)):
        if xc>-.6:p.box((xc,1.912,1.72),(.333,.168,.137),G,.014)
        for j,label in enumerate(labels):
            x=xc+step*(j-(len(labels)-1)/2)
            if xc>-.6:p.box((x,1.81,1.707),(.07,.055,.044),P if j!=1 else T,.006)
            if hero:
                p.box((x,1.838,1.752),(step-.012,.082,.039),G,.007)
                p.label(label,(x,1.793,1.752),X,Z,.0215,L if label!='STOP' else A)
                if xc>-.6:p.box((x,1.779,1.705),(.024,.013,.008),C,.002)
    for x in (-1.034,-.92,-.478,-.361):
        p.box((x,1.795,1.716),(.014,.116,.066),T,.004)
    p.box((-.42,1.772,1.68),(.118,.094,.011),O,.003)
    p.box((-.175,1.885,1.795),(.318,.111,.036),G,.008)
    for x,label in ((-.273,'AID'),(-.175,'HOME'),(-.077,'NAV')):
        p.box((x,1.807,1.804),(.078,.056,.045),G,.009)
        if hero:
            p.box((x,1.804,1.827),(.031,.012,.004),C,.001)
            p.label(label,(x,1.776,1.804),X,Z,.018,L)

def fitout(p,door,deck,lab,dock,lidpart,pod,pad,lod):
    # Restore the field-proven dock and pressure door before fitting the new shroud.
    g3.service(p,door,lab,dock,lidpart,pod,pad,lod)
    hero=lod<2
    for s in (-1,1):
        # The elastic secondary gasket is fixed to the inner leaf.
        door.box((-1.423,PORT+s*.528,2.067),(.029,.025,1.954),B,.007)
        door.box((-1.565,PORT+s*.482,2.338),(.028,.019,.812),T,.006)
        p.box((s*1.452,-1.053,1.453),(.198,.128,.915),G,.023)
        # Overhead load rails, tie brackets and illuminated aisle strips.
        lab.box((s*1.104,-.873,2.877),(.47,2.42,.182),P,.028)
        lab.box((s*1.104,-.876,2.785),(.396,2.291,.035),G,.009)
        lab.box((s*1.049,-.881,2.766),(.082,2.112,.013),L,.004)
        deck.beam((s*1.312,.233,2.794),(s*.948,.233,2.998),.098,.099,G)
        deck.box((s*1.249,.254,2.444),(.096,.143,.753),P,.018)
        deck.rod((s*1.151,.236,2.192),(s*1.151,.236,2.651),.028,T,12)
        deck.rod((s*1.151,.236,2.243),(s*1.151,.236,2.598),.034,B,12)
        for z in (2.21,2.63):deck.box((s*1.193,.233,z),(.127,.071,.049),G,.012)
        if hero:
            for y in (-1.753,-1.08,-.392,.16):
                lab.box((s*.862,y,2.871),(.031,.072,.093),T,.007)
                lab.box((s*.842,y,2.87),(.019,.042,.037),O,.004)
            for i in range(5):
                deck.box((s*.557,-1.818+i*.526,1.013),(.014,.275,.006),L,.002)
        # Flush clamp witness marks and guide channels on the interchangeable cassette.
        dock.box((s*1.054,-3.268,1.529),(.084,.151,1.473),G,.012)
        dock.box((s*1.117,-3.154,1.509),(.062,.218,1.365),T,.013)
        dock.box((s*1.098,-3.286,1.544),(.061,.045,.624),L,.007)
        pod.box((s*.482,-3.266,1.477),(.806,.018,.246),D,.008)
        pod.box((s*.473,-3.283,1.492),(.64,.032,.116),G,.013)
        if hero:
            pod.label('01   /   REGOLITH' if s<0 else '02   /   CORES',(s*.474,-3.303,1.49),X,Z,.047,P)
            pod.box((s*.782,-3.305,1.49),(.017,.019,.068),C,.003)
            for z in (1.141,2.002):
                pod.box((s*.933,-3.349,z),(.134,.03,.036),T,.008)
                pod.box((s*.877,-3.365,z),(.054,.016,.043),O,.005)
        # Guard the nested pallet, leaving the survey deck and upper hinge unobstructed.
        lidpart.box((s*.957,-3.304,2.693),(.084,.108,.591),T,.018)
        lidpart.box((s*.724,-3.334,2.491),(.381,.038,.03),L,.007)
        dock.box((s*.329,-3.218,2.293),(.285,.055,.048),G,.009)
        if hero:
            for j in range(5):
                dock.box((s*(.228+j*.048),-3.252,2.293),(.027,.015,.025),T,.003)
            pad.box((s*.698,-2.945,2.458),(.022,.354,.005),L,.002)
            for y in (-3.074,-2.814):pad.box((s*.236,y,2.461),(.073,.076,.004),T,.001)
    if hero:
        door.box((-1.408,PORT,1.705),(.039,.311,.146),G,.009)
        door.rod((-1.401,PORT,1.715),(-1.358,PORT,1.715),.059,T,18)
        door.box((-1.352,PORT,1.716),(.026,.196,.028),O,.006)
        door.label('RELEASE',(-1.384,PORT,1.658),Y,Z,.026,W)
        lidpart.box((0,-3.33,2.937),(1.771,.052,.044),T,.009)
        lidpart.box((0,-3.36,2.937),(.688,.023,.026),L,.006)
        p.label('ISOLATE',(1.593,.721,1.562),Y,Z,.026,G)
    # Only stationary assemblies with a common visibility policy share a draw.
    combine(p,dock)
    combine(deck,lab)

def design(lod,hardware,keys):
    parts={}
    def new(name,group,pivot=(0,0,0)):
        if name in ('HatchPane','Survey','Array') or name in parent_parts:return Retain(pivot,lod)
        parts[name]=Panel(name,group,lod,pivot)
        return parts[name]
    p=new('Coachwork','BODY')
    receive(p,hardware['Keel'],hardware['Keel'].matrix_world,keys)
    visor(p,new('Panorama','GLASS'),lod)
    canopy(p,lod)
    running4(p,new('Wheel','WHEELS'),new('Wishbone','SUSPENSION'),new('Strut','SUSPENSION'),lod,hardware,keys)
    stock.access(new,lod)
    combine(p,parts.pop('Threshold'))
    stock.deck(new,lod)
    stock.payload(new,lod)
    deck=parts['FlightDeck']
    instruments(deck,lod)
    combine(parts['Dock'],parts.pop('DroneBay'))
    fitout(p,parts['PortHatch'],deck,parts.pop('Lab'),parts.pop('Dock'),parts['BayLid'],parts['Science'],parts['Tray'],lod)
    return parts
