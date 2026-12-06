"""Exterior load shell, pressure apertures, propulsion bay, gear and boarding machinery."""
from math import sin, cos, pi
from meshkit import Part, Vector, DEG, X, Y, Z

DECK=6.40
PORT_Y=-3.23*cos(16*DEG)
ANGLES=(-16,16,42,65,90,115,138,164,196,222,245,270,295,318)
PROFILE=((1.52,2.53),(1.84,2.99),(2.22,3.16),(3.35,3.22),(4.78,3.25),
         (6.40,3.23),(7.36,3.17),(8.55,2.76),(8.83,2.65),(9.76,2.12),
         (10.69,1.41),(11.37,.87),(11.72,.52))
FRONT=(0,1,2,12,13)

def radial(a):
    return Vector((sin(a*DEG),cos(a*DEG),0))

def tangent(a):
    return Vector((cos(a*DEG),-sin(a*DEG),0))

def point(i,j,inset=0):
    z,r=PROFILE[j]
    a=ANGLES[i%len(ANGLES)]
    if 6.4<=z<=8.55:
        # Aft flat hardpoint stays vertical where the hatch hinge and seal attach.
        aft=max(0,min(1,(abs((a+180)%360-180)-115)/49))
        r+=(3.23-r)*aft
    return radial(a)*(r-inset)+Z*z

def empty_cell(i,j):
    return (i==7 and j in (5,6)) or (i in FRONT and j==6)

def bilinear(q,u,v):
    return q[0]*(1-u)*(1-v)+q[1]*u*(1-v)+q[2]*u*v+q[3]*(1-u)*v

def tile(p,q,mat,back,margin=.024,cut=.055):
    u=min(.15,margin/(q[1]-q[0]).length)
    v=min(.15,margin/(q[3]-q[0]).length)
    dx=min(.12,cut/(q[1]-q[0]).length)
    dy=min(.12,cut/(q[3]-q[0]).length)
    uv=((u+dx,v),(1-u-dx,v),(1-u,v+dy),(1-u,1-v-dy),(1-u-dx,1-v),
        (u+dx,1-v),(u,1-v-dy),(u,v+dy))
    points=[bilinear(q,*coords) for coords in uv]
    p.prism(points,[x+back for x in points],mat)

def structure(lod, add):
    hull=add("PressureVessel","EXTERIOR")
    skin=add("ServicePanels","EXTERIOR")
    arch=add("CanopyFrames","COCKPIT")
    glass=add("PressureWindows","COCKPIT")
    gearbase=add("BearingCarriers","LANDING_GEAR")
    nav=add("PositionLights","LIGHTS")
    n=len(ANGLES)
    verts=[point(i,j,d) for d in (0,.12) for j in range(len(PROFILE)) for i in range(n)]
    offset=n*len(PROFILE)
    faces=[]
    edges={}
    for j in range(len(PROFILE)-1):
        for i in range(n):
            if empty_cell(i,j): continue
            k=(i+1)%n
            ids=[j*n+i,j*n+k,(j+1)*n+k,(j+1)*n+i]
            faces.extend([tuple(ids),tuple(t+offset for t in ids[::-1])])
            for a,b in zip(ids,ids[1:]+ids[:1]):
                e=tuple(sorted((a,b)))
                if e in edges: del edges[e]
                else: edges[e]=(a,b)
            q=[verts[t] for t in ids]
            inward=(bilinear(q,.5,0)-Z*PROFILE[j][0]).normalized()
            hull.hull(q+[verts[t+offset] for t in ids])
            finish="Thermal" if j<2 else "Graphite" if j==2 else "Ceramic"
            if j==7 and i in FRONT: finish="Graphite"
            if j>9 and i in (3,11): finish="Graphite"
            tile(skin,[p+inward*.016 for p in q],finish,-inward*.022,.013 if lod<3 else .007)
            if lod==0 and j in (1,3,4,8,9) and (i%2==0 or j==4):
                for u,v in ((.08,.10),(.92,.10),(.08,.90),(.92,.90)):
                    a=bilinear(q,u,v)+inward*.018
                    skin.rod(a,a+inward*.006,.013,"Titanium",8)
            if lod<3 and j in (3,8) and i%3==0 and i!=0:
                patch=[bilinear(q,u,v)+inward*.035 for u,v in ((.18,.21),(.82,.21),(.82,.75),(.18,.75))]
                tile(skin,patch,"Graphite",-inward*.024,.006,.03)
                tile(skin,[p+inward*.006 for p in patch],"Pearl",-inward*.01,.031,.03)
                if lod<2:
                    a=bilinear(q,.30,.47)+inward*.045
                    skin.rod(a,a+inward*.009,.027,"Graphite",10)
    for a,b in edges.values(): faces.append((a,b,b+offset,a+offset))
    hull.solid(verts,faces,"Graphite")
    # Closures terminate against the annular lips of the pressure shell.
    for j,dirz in ((0,1),(-1,-1)):
        q=[point(i,j,.118) for i in range(n)]
        hull.prism(q,[p+Z*dirz*.10 for p in q],"Thermal" if j==0 else "Titanium")
    skin.lathe((0,0,11.70),Z,[(0,.52),(.075,.50),(.14,.39),(.16,.32)],"Graphite")
    skin.lathe((0,0,11.85),Z,[(0,.24),(.09,.18),(.13,.085)],"Pearl")
    skin.rod((0,0,11.95),(0,0,12.28),.016,"Titanium",10,.009)
    for i in FRONT:
        q=[point(i,6,.07),point(i+1,6,.07),point(i+1,7,.07),point(i,7,.07)]
        normal=(bilinear(q,.5,0)-Z*7.36).normalized()
        glass.prism(q,[p-normal*.018 for p in q],"Glass")
        glass.hull(q+[p-normal*.035 for p in q])
        for a,b in zip(q,q[1:]+q[:1]):
            arch.beam(a,b,.095,.095,"Graphite",normal)
            if lod<2: arch.rod(a+normal*.05,b+normal*.05,.013,"Titanium",8)
    if lod<3:
        # Fine livery follows the panel surface. This position is clear of window apertures.
        i=0
        q=[point(i,4),point(i+1,4),point(i+1,5),point(i,5)]
        o=bilinear(q,.5,.58)+Y*.042
        skin.label("O D Y S S E Y",o,-X,Z,.214,"Graphite")
        if lod<2:
            skin.label("E X P L O R E R     /     N X   0 1",o-Z*.23,-X,Z,.067,"Graphite")
            for sign in (-1,1):
                a=o+X*sign*.16+Z*.27
                skin.beam(a,a+X*sign*.29-Z*.05,.027,.012,"Orange",Y)
        for i,a in ((3,77.5),(10,257.5)):
            q=[point(i,4),point(i+1,4),point(i+1,5),point(i,5)]
            direction=radial(a)
            skin.label("01",bilinear(q,.5,.67)+direction*.042,-tangent(a),Z,.47,"Graphite")
    # Two external systems spines return to the landing-bearing ring. Access covers
    # expose the service conduits at each deck without cutting the pressure vessel.
    for i in (2,5,9,12):
        for j in (2,3,4,5):
            q=[point(i,j),point(i+1,j),point(i+1,j+1),point(i,j+1)]
            a=(ANGLES[i]+ANGLES[i+1])*.5
            d,t=radial(a),tangent(a)
            patch=[bilinear(q,u,v)+d*.043 for u,v in ((.36,.025),(.65,.025),(.65,.975),(.36,.975))]
            tile(skin,patch,"Graphite",-d*.045,.009,.052)
            if lod<3:
                center=bilinear(q,.505,.5)+d*.068
                if j in (3,5):
                    for k in range(5):
                        skin.box(center+Z*(k-2)*.040,(.23,.036,.018),"Thermal",.004,(t,d,Z))
                else:
                    skin.box(center,(.15,.035,.44),"Pearl",.015,(t,d,Z))
        if i in (2,12):
            for j in (3,4):
                q=[point(i,j),point(i+1,j),point(i+1,j+1),point(i,j+1)]
                d=radial((ANGLES[i]+ANGLES[i+1])*.5)
                mark=[bilinear(q,u,v)+d*.029 for u,v in ((.09,.09),(.151,.09),(.285,.91),(.225,.91))]
                skin.prism(mark,[v-d*.008 for v in mark],"Graphite")
    for a in (77.5,282.5,180):
        d,u=radial(a),tangent(a)
        o=d*(3.13 if a!=180 else 3.04)+Z*5.5
        nav.box(o,(.24,.20,.46),"Graphite",.04,(u,d,Z))
        nav.box(o+d*.112,(.075,.035,.23),"Amber" if a==282.5 else "Cyan",.014,(u,d,Z))
    deck=add("PressureDeck","INTERIOR")
    for z,thk,rad,mat in ((DECK,.14,3.23,"Deck"),(8.76,.10,2.63,"Pearl")):
        top=[radial(a)*rad+Z*z for a in ANGLES]
        low=[p-Z*thk for p in top]
        deck.prism(top,low,mat)
        deck.hull(top+low)
    if lod<3:
        for y in (-2.62,-2.07,-1.51,-.92,-.34,.25,.84,1.43):
            deck.box((0,y,DECK+.007),(.95,.52,.014),"Graphite",.027)
            if lod<2:
                for x in (-.44,.44):
                    deck.box((x,y,DECK+.018),(.019,.30,.008),"Titanium",0)
        for a in (68,112,248,292):
            d=radial(a)
            arch.beam(d*2.99+Z*DECK,d*2.54+Z*8.66,.12,.13,"Titanium",d)
    propulsion(lod,add,gearbase)
    airlock(lod,add)

def propulsion(lod,add,fixed):
    bay=add("ThrustFrame","PROPULSION")
    bay.lathe((0,0,1.47),Z,[(0,2.43),(.10,2.58),(.25,2.55),(.28,2.41)],"Thermal")
    # Lower tank and upper pressure equipment occupy the volume below the crew deck.
    for c,h,r in ((2.02,1.94,2.42),(4.03,1.84,2.26)):
        bay.lathe((0,0,c),Z,[(0,r*.69),(.13,r*.91),(.30,r),(h-.30,r),(h-.13,r*.91),(h,r*.69)],"Titanium")
        bay.lathe((0,0,c+.34),Z,[(0,r+.03),(.072,r+.03),(.072,r-.01),(0,r-.01)],"Graphite",closed=True)
    for i,a in enumerate((0,120,240),1):
        d,u=radial(a),tangent(a)
        o=d*1.28
        bell=add(f"MainEngine{i}","PROPULSION",o+Z*1.60)
        bell.lathe(o,Z,[(.43,.67),(.47,.69),(.56,.65),(.75,.55),(1.00,.40),(1.21,.26),
                        (1.32,.23),(1.40,.28),(1.47,.33),(1.47,.24),(1.26,.18),(.98,.33),(.68,.53),(.43,.62)],"HotMetal",closed=True)
        bell.lathe(o,Z,[(1.40,.29),(1.46,.33),(1.58,.33),(1.63,.27)],"Titanium")
        if lod<3:
            for h,r in ((.46,.687),(.58,.64),(.70,.58),(1.28,.252),(1.39,.30)):
                bell.lathe(o,Z,[(h,r),(h+.028,r-.005),(h+.028,r-.022),(h,r-.017)],"Graphite" if h<1 else "Titanium",closed=True)
        for s in (-1,1):
            bay.beam(o+u*s*.25+Z*1.46,d*2.33+u*s*.49+Z*1.75,.12,.16,"Titanium")
    for j,a in enumerate((47,133,227,313),1):
        d,t=radial(a),tangent(a)
        pivot=d*3.12+Z*2.84
        foot=d*4.26+Z*.095
        fixed.box(pivot-d*.09,(.95,.53,.78),"Graphite",.09,(t,d,Z))
        fixed.rod(pivot-t*.50,pivot+t*.50,.215,"Titanium")
        gear=add(f"LandingLeg{j}","LANDING_GEAR",pivot)
        gear.motion=("rotate",t,146)
        for s in (-1,1):
            a0=pivot+t*s*.34
            a1=foot+t*s*.15+Z*.21
            gear.beam(a0,a1,.15,.19,"Titanium",t)
            gear.rod(a0-t*.077,a0+t*.077,.23,"Graphite")
            gear.rod(a0-t*.085,a0+t*.085,.145,"Pearl")
            gear.beam(a0.lerp(a1,.12),a0.lerp(a1,.52),.22,.23,"Ceramic",t)
        mid=pivot.lerp(foot,.64)
        gear.rod(pivot-d*.15,mid,.136,"Thermal")
        gear.rod(mid,foot+Z*.12,.085,"Titanium")
        gear.box(foot,(.70,.69,.19),"Graphite",.065,(t,d,Z),True)
        gear.box(foot+Z*.116,(.46,.43,.069),"Titanium",.03,(t,d,Z))
        if lod<2:
            for s in (-1,1):
                gear.rod(foot+t*s*.23,foot+t*s*.23+Z*.12,.035,"Orange",10)
    rcs=add("RCSManifolds","PROPULSION")
    for a in (57,123,237,303):
        d,t=radial(a),tangent(a)
        for z,r in ((2.35,3.05),(9.0,2.44)):
            o=d*r+Z*z
            rcs.box(o,(.47,.39,.40),"Graphite",.055,(t,d,Z))
            for side in (-1,1):
                axis=(t*side*.86+d*.50).normalized()
                rcs.lathe(o+d*.13+t*side*.17,axis,[(0,.074),(.16,.135),(.18,.136),(.18,.103),(.055,.048),(0,.048)],"HotMetal",closed=True)
            axis=(Z*(-1 if z<3 else 1)+d*.30).normalized()
            rcs.lathe(o+d*.17+Z*(.12 if z>3 else -.12),axis,[(0,.07),(.18,.115),(.18,.09),(.03,.043),(0,.043)],"Titanium",closed=True)

def airlock(lod,add):
    wall=add("AirlockLiner","AIRLOCK")
    outer=add("HatchFrame","AIRLOCK")
    z=DECK
    # Outer frame connects the exact 32-degree aft face to its clear 1.40 m opening.
    hw=3.23*sin(16*DEG)
    for side in (-1,1):
        outer.box((side*(hw+.70)/2,PORT_Y+.035,z+1.075),(hw-.70,.19,2.15),"Titanium",.022,collide=True)
        outer.box((side*.728,PORT_Y-.067,z+1.05),(.048,.035,2.10),"Rubber",.009)
    outer.box((0,PORT_Y+.035,z+2.116),(1.403,.19,.068),"Titanium",.018,collide=True)
    # Flush the threshold with the deck and lift landing for suited crew.
    outer.box((0,PORT_Y+.01,z-.0195),(1.43,.26,.039),"Titanium",.009,collide=True)
    for y in (PORT_Y+.19,-1.96,-1.52):
        outer.box((-.747,y,z+1.16),(.10,.16,.24),"Graphite",.015)
        outer.box((-.69,y,z+1.16),(.018,.094,.093),"Cyan",.006)
    for s in (-1,1):
        for i in range(3 if lod<3 else 1):
            y=PORT_Y+.37+i*.39
            wall.box((s*.758,y,z+1.56),(.035,.35,.60),"Ceramic",.024)
            wall.box((s*.735,y,z+1.785),(.014,.26,.024),"Graphite",.003)
            if lod<2:
                wall.label(("A 01","EQUALIZE","LOCK")[i],(s*.734,y,z+1.56),-s*Y,Z,.040,"Graphite")
        wall.box((s*.757,-2.43,z+.26),(.041,1.24,.22),"Graphite",.019)
    hatch=add("EntryHatch","AIRLOCK",(.70,PORT_Y-.082,z))
    hatch.motion=("rotate",Z,99)
    hatch.box((0,PORT_Y-.079,z+1.051),(1.403,.14,2.10),"Graphite",.046,collide=True)
    for s in (-1,1):
        p=PORT_Y-.079+s*.076
        hatch.box((0,p,z+1.05),(1.32,.029,1.98),"Ceramic",.06)
        hatch.box((-.39,p+s*.044,z+1.08),(.24,.061,.074),"Orange",.02)
        if lod<3:
            hatch.label("EXPLORER   /   A01",(0,p+s*.023,z+1.59),-s*X,Z,.064,"Graphite")
            for h in (.45,1.75):
                hatch.box((-.53,p+s*.024,z+h),(.079,.03,.16),"Titanium",.012)
    for h in (.37,1.08,1.78):
        hinge=Vector((.70,PORT_Y-.082,z+h))
        outer.rod(hinge-Z*.085,hinge+Z*.085,.071,"Graphite",16)
        hatch.rod(hinge+Z*.085,hinge+Z*.17,.065,"Titanium",16)
    inner_y=-1.74
    for s in (-1,1):
        wall.box((s*.844,(PORT_Y+inner_y)/2,z+1.11),(.14,inner_y-PORT_Y,2.22),"Pearl",.035,collide=True)
        wall.box((s*1.08,inner_y,z+1.08),(.80,.18,2.16),"Graphite",.035,collide=True)
        wall.box((s*.767,-2.42,z+.98),(.04,.77,.08),"Titanium",.018)
        leaf=add("InnerDoor"+("Starboard" if s>0 else "Port"),"AIRLOCK",(s*.34,inner_y,z))
        leaf.motion=("slide",X*s,.69)
        leaf.box((s*.34,inner_y,z+1.038),(.68,.105,2.075),"Ceramic",.03,collide=True)
        leaf.box((s*.32,inner_y-.055,z+1.15),(.56,.024,.075),"Orange",.006)
    wall.box((0,inner_y,z+2.15),(1.36,.18,.15),"Titanium",.02,collide=True)
    wall.box((0,-2.43,z+2.226),(1.70,1.38,.12),"Pearl",.03,collide=True)
    # Lift runs on telescoping aft guides. Seat/flight interlocks require upper docking.
    guides=add("BoardingMast","AIRLOCK")
    for s in (-1,1):
        x=s*.99
        guides.box((x,PORT_Y-.19,4.06),(.13,.14,5.30),"Graphite",.022)
        guides.box((x,PORT_Y-.20,1.30),(.086,.09,2.55),"Titanium",.015)
        guides.beam((x,PORT_Y+.15,2.82),(x,PORT_Y-.19,3.08),.12,.14,"Titanium")
    lift=add("BoardingLift","AIRLOCK",(0,PORT_Y-.94,.10))
    lift.motion=("slide",Z,DECK-.10)
    lift.box((0,PORT_Y-1.15,.047),(2.09,2.30,.106),"Graphite",.045,collide=True)
    for s in (-1,1):
        for y in (-.22,-1.98):
            lift.rod((s,PORT_Y+y,.10),(s,PORT_Y+y,1.12),.042,"Titanium",12)
        lift.box((s,PORT_Y-1.10,1.13),(.075,1.86,.075),"Orange",.015,collide=True)
        lift.box((s,PORT_Y-1.10,.52),(.04,1.84,1.0),"Titanium",.012,collide=True) if lod==3 else None
        if lod!=3:
            # Collision guard spans the space between the physical rails.
            lift.box((s,PORT_Y-1.10,.53),(.047,1.84,.057),"Titanium",.012)
            lift.hull([Vector((s+dx,PORT_Y-1.10+dy,.61+dz)) for dx in (-.028,.028) for dy in (-.92,.92) for dz in (-.50,.50)])
    if lod<2:
        for i in range(13):
            lift.box((0,PORT_Y-.14-.157*i,.103),(1.72,.022,.006),"Titanium",0)
    lift.box((-.89,PORT_Y-1.51,1.04),(.145,.16,.17),"Graphite",.024)
    lift.box((-.89,PORT_Y-1.597,1.06),(.082,.018,.072),"Cyan",.012)
    lift.box((-.87,PORT_Y-1.75,1.08),(.12,.15,.16),"Graphite",.018)
    lift.box((-.80,PORT_Y-1.75,1.08),(.014,.093,.08),"Orange",.006)
