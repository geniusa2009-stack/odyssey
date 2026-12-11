"""Explorer pressure shells and service hardware. Blender units are metres, +Y forward."""
from math import cos, sin, pi
from mathutils import Vector
from meshkit import X,Y,Z,DEG
from structure import DECK,PORT_Y,airlock,radial,tangent


PROFILES={
    2: dict(angles=(18,43,68,92,117,140,164,196,220,243,268,292,317,342),
            z=(1.50,1.87,2.43,3.48,4.94,6.40,7.24,8.57,8.90,9.83,10.75,11.63,12.19),
            r=(2.49,2.91,3.10,3.15,3.23,3.25,3.18,2.79,2.65,2.17,1.54,.89,.40),
            extent=69, beam=1.02,fore=.035, frames=.068,foot=4.13, engine=1.25,
            top=12.58, grade=.40,metal=.38),
    3: dict(angles=(22,49,78,97,119,143,164,196,217,241,263,282,311,338),
            z=(1.48,1.84,2.52,3.48,4.98,6.40,7.15,8.67,9.03,10.05,11.28,12.02,12.74),
            r=(2.34,2.74,2.93,3.09,3.24,3.30,3.17,2.91,2.73,2.15,1.53,.96,.38),
            extent=79,beam=1.075,fore=.065,frames=.058,foot=4.32,engine=1.20,
            top=13.08,grade=.35,metal=.42),
    4: dict(angles=(26,54,86,106,126,145,164,196,215,234,254,274,306,334),
            z=(1.42,1.85,2.58,3.55,5.04,6.40,7.03,8.79,9.17,10.58,11.74,12.75,13.41),
            r=(2.25,2.66,2.92,3.06,3.24,3.34,3.26,3.00,2.74,2.20,1.51,.83,.29),
            extent=87,beam=1.12,fore=.078,frames=.047,foot=4.47,engine=1.13,
            top=13.76,grade=.31,metal=.46),
}

def profile(g):
    p=PROFILES[g].copy()
    p["finishes"]={
        "Ceramic":([.79,.81,.78],p["grade"],.24,0,1),
        "Pearl":([.53,.57,.565],p["grade"]+.05,.32,0,1),
        "Titanium":([.34,.38,.40],.30,p["metal"]+.43,0,1),
        "Glass":([.20,.34,.37],.115,.035,0,.12 if g==2 else .095),
        "Graphite":([.045,.054,.060],.36,.48,0,1),
    }
    if g==4:
        p["finishes"]["Graphite"]=([.034,.048,.063],.28,.53,0,1)
        p["finishes"]["Ceramic"]=([.81,.83,.80],.30,.26,0,1)
    return p

def signed(a):
    return (a+180)%360-180

def shell(p,a,j,v=0,offset=0):
    # Port seal and lift landing are a common planar mating interface in every build.
    aft=max(0,min(1,(abs(signed(a))-116)/48))
    def ring(k):
        rr=p["r"][k]
        zz=p["z"][k]
        # The dock stays planar. Outside the cabin, three keel bays fair into the engine deck.
        if p["top"]>=13 and k<5:
            rr+=(.10 if k<3 else .046)*(1+cos(3*a*DEG))*.5
        if p["top"]>=13 and k in (6,7):
            forward=max(0,cos(a*DEG))
            zz+=(-.14 if k==6 else .09)*forward**2
        if 5<=k<=7:
            rr+=(3.23-rr)*aft
            zz+=([6.40,7.36,8.55][k-5]-zz)*aft
        theta=a*DEG
        x=sin(theta)*rr*(1+(p["beam"]-1)*(1-aft))
        y=cos(theta)*rr*(1+p["fore"]*max(0,cos(theta))**2)
        if abs(signed(a))>=164-1e-7:
            y=-rr*cos(16*DEG)
            x=rr*sin(16*DEG)*(180-(a%360))/16
        return Vector((x,y,zz))
    pos=ring(j) if not v else ring(j).lerp(ring(j+1),v)
    normal=Vector((pos.x,pos.y,0)).normalized()
    return pos+normal*offset

def skin_strip(part,p,lo,hi,j,v0,v1,front,back,mat,n):
    # One continuous pressed skin per manufacturing panel, with rounded body cross section.
    if p["top"]>13.5 and part.name=="ServicePanels" and part.lod>=2 and front-back<=.026:
        # Bonded outer faces sit directly on the opaque vessel. Keep their boundaries
        # and finish breaks at distance while removing the enclosed underside and hems.
        points=[shell(p,lo+(hi-lo)*k/n,j,v,front) for v in (v0,v1) for k in range(n+1)]
        w=n+1
        part.solid(points,[(k,w+k,w+k+1,k+1) for k in range(n)],mat)
        return
    rows=[]
    for depth in (front,back):
        for v in (v0,v1):
            rows.extend(shell(p,lo+(hi-lo)*k/n,j,v,depth) for k in range(n+1))
    w=n+1
    faces=[]
    for k in range(n):
        faces.extend([(k,k+1,w+k+1,w+k),(2*w+k,3*w+k,3*w+k+1,2*w+k+1),
                      (k,2*w+k,2*w+k+1,k+1),(w+k,w+k+1,3*w+k+1,3*w+k)])
    faces.extend([(0,w,3*w,2*w),(n,2*w+n,3*w+n,w+n)])
    part.solid(rows,faces,mat)

def lens(part,o,d,t,mat,length=.28):
    part.box(o,(length+.08,.065,.080),"Graphite",.018,(t,d,Z))
    part.box(o+d*.038,(length,.024,.038),mat,.01,(t,d,Z))

def scarf_cover(part,p,lo,hi,j,sign,mat,n):
    # Scarfed cover follows the forward shoulder feed; both edges lie on the shell.
    edges=[[],[]]
    for i in range(n+1):
        a=lo+(hi-lo)*i/n
        v=.065+.76*((a-10)/72)**.82
        for edge,rise in zip(edges,(0,.12)):
            edge.append(shell(p,sign*a,j,v+rise,.038))
    face=edges[0]+list(reversed(edges[1]))
    back=[pt-Vector((pt.x,pt.y,0)).normalized()*.017 for pt in face]
    # Make individual curved quads, preserving the stamped shoulder contour at all LODs.
    for i in range(n):
        indices=(i,i+1,2*n-i,2*n+1-i)
        part.prism([face[k] for k in indices],[back[k] for k in indices],mat)

def build(g,lod,add):
    p=profile(g)
    hull=add("PressureVessel","EXTERIOR")
    skin=add("ServicePanels","EXTERIOR")
    frames=add("CanopyFrames","COCKPIT")
    glass=add("PressureWindows","COCKPIT")
    fixed=add("BearingCarriers","LANDING_GEAR")
    nav=add("PositionLights","LIGHTS")
    deck=add("PressureDeck","INTERIOR")
    angles=p["angles"]
    seg=[4,3,2,1][lod]
    for i,aa in enumerate(angles):
        bb=angles[i+1] if i+1<len(angles) else angles[0]+360
        mid=(aa+bb)*.5
        a=signed(mid)
        d,t=radial(mid),tangent(mid)
        for j in range(len(p["z"])-1):
            if aa==164 and j in (5,6):
                continue
            glazing=j==6 and abs(a)<p["extent"]
            body=glass if glazing else hull
            front=-.027 if glazing else 0
            depth=-.055 if glazing else -.105
            skin_strip(body,p,aa,bb,j,0,1,front,depth,"Glass" if glazing else "Graphite",seg)
            # Two convex wedges follow the curvature. Neither crosses a doorway.
            for k in range(2):
                lo=aa+(bb-aa)*k/2
                hi=aa+(bb-aa)*(k+1)/2
                body.hull([shell(p,angle,j,z,ofs) for angle in (lo,hi) for z in (0,1) for ofs in (front,depth)])
            if glazing:
                for angle in (aa,):
                    low,high=(shell(p,angle,6,z,.005) for z in (0,1))
                    frames.beam(low,high,p["frames"],.085,"Graphite",radial(angle))
                    if lod<2: frames.beam(low+radial(angle)*.04,high+radial(angle)*.04,.018,.023,"Titanium",radial(angle))
                for low,high in ((0,.035),(.955,1)):
                    skin_strip(frames,p,aa,bb,6,low,high,.028,-.062,"Graphite",seg)
                continue
            finish="Thermal" if j<2 else "Pearl" if j==2 else "Ceramic"
            if j==7 and abs(a)<p["extent"]+3:finish="Graphite"
            if j in (9,10) and abs(a)>135:finish="Pearl"
            skin_strip(skin,p,aa+.19,bb-.19,j,.012,.988,.016,-.009,finish,seg)
            # Access fasteners occur only on removable inspection covers.
            if j in (3,8) and i%3==1:
                lo,hi=aa+(bb-aa)*.20,aa+(bb-aa)*.77
                skin_strip(skin,p,lo,hi,j,.18,.80,.038,.016,"Graphite",seg)
                skin_strip(skin,p,lo+.40,hi-.40,j,.203,.774,.043,.034,"Pearl",seg)
                if lod<2:
                    for ang in (lo+1,hi-1):
                        for z in (.27,.70):
                            o=shell(p,ang,j,z,.046)
                            skin.rod(o,o+radial(ang)*.009,.016,"Titanium",8)
            if g==2 and j in (3,4) and (63<abs(a)<106 or 114<abs(a)<141):
                # Removable heat-exchanger panels sit outside the pressure skin.
                selflo,selfhi=aa+(bb-aa)*.16,bb-(bb-aa)*.16
                skin_strip(skin,p,selflo,selfhi,j,.08,.93,.047,.015,"Graphite",seg)
                for k in range([7,5,3,2][lod]):
                    v=.17+k*.66/max(1,[7,5,3,2][lod]-1)
                    skin_strip(skin,p,selflo+.65,selfhi-.65,j,v,v+.025,.064,.046,"Titanium",seg)
            if g>=3 and j in (2,3,4,5) and 82<abs(a)<126:
                # Carbon radiator blades follow the service bay. Their lower plenum
                # converges on the thrust ring, independent of the pressure liner.
                near,far=aa+(bb-aa)*.15,aa+(bb-aa)*.85
                skin_strip(skin,p,near,far,j,.005,.994,.063,.018,"Graphite",seg)
                strips=([5,4,2,1] if g==4 else [5,4,3,2])[lod]
                for k in range(strips):
                    angle=near+(k+.5)*(far-near)/strips
                    skin_strip(skin,p,angle-.35,angle+.35,j,.048,.95,.082,.062,"Titanium",1)
            if g>=3 and j in (2,3,4,5) and (30<abs(a)<55 or 130<abs(a)<153):
                # Narrow closed-section thrust longeron above each landing trunnion.
                c=aa+(bb-aa)*(.46 if a<0 else .54)
                spread=(3.45,3.0,2.40,1.65)[j-2]
                skin_strip(skin,p,c-spread,c+spread,j,.002,.998,.086,.012,"Pearl",seg)
            if g==4 and j==1:
                # Removable circumferential thermal manifold cover over the thrust ring.
                skin_strip(skin,p,aa+.24,bb-.24,j,.58,.97,.074,.010,"Graphite",seg)
                skin_strip(skin,p,aa+.24,bb-.24,j,.90,.94,.080,.069,"Titanium",seg)
    if g==4:
        for sign in (-1,1):
            for first,last in ((10.2,25.8),(26.2,53.8),(54.2,81.3)):
                scarf_cover(skin,p,first,last,4,sign,"Graphite",seg)
            for a in (67,76):
                o=shell(p,a*sign,5,.72,.047)
                lens(nav,o,radial(a*sign),tangent(a*sign),"Cyan",.30 if a==67 else .12)
    # Seal the non-window end jamb on each side of the wraparound canopy.
    for a in (max(v for v in angles if v<=p["extent"]+1), min(v for v in angles if v>=360-p["extent"]-1)):
        frames.beam(shell(p,a,6,0,.006),shell(p,a,6,1,.006),p["frames"],.085,"Graphite",radial(a))
    loop=[aa+(bb-aa)*k/seg for i,aa in enumerate(angles)
          for bb in [angles[i+1] if i+1<len(angles) else angles[0]+360] for k in range(seg)]
    for j,dz in ((0,.07),(len(p["z"])-1,-.06)):
        edge=[shell(p,q,j,offset=-.012) for q in loop]
        hull.prism(edge,[pt+Z*dz for pt in edge],"Thermal" if j==0 else "Titanium")
    last=p["z"][-1]
    skin.lathe((0,0,last-.05),Z,[(0,p["r"][-1]),(.085,p["r"][-1]*.91),(.16,p["r"][-1]*.61)],"Graphite")
    skin.lathe((0,0,last+.095),Z,[(0,p["r"][-1]*.59),(p["top"]-last-.095,.055)],"Pearl")
    # Crew deck and overhead liner close within the actual shell.
    for j,v,thick,mat in ((5,0,.14,"Deck"),(7,.32,.08,"Pearl")):
        edge=[shell(p,q,j,v,-.08) for q in loop]
        if j==5:
            # Flat pressure threshold extends across the rear docking sill.
            edge=[Vector((pt.x, min(pt.y,PORT_Y) if abs(pt.x)<.88 and pt.y<-2.9 else pt.y,DECK)) for pt in edge]
        else:
            edge=[Vector((pt.x,pt.y,8.75)) for pt in edge]
        low=[pt-Z*thick for pt in edge]
        deck.prism(edge,low,mat)
        deck.hull(edge+low)
    if lod<3:
        for y in (-2.68,-2.05,-1.42,-.79,-.16,.47):
            deck.box((0,y,DECK+.006),(1.03,.59,.012),"Graphite",.025)
            if lod<2:
                for x in (-.47,.47):deck.box((x,y,DECK+.015),(.014,.26,.009),"Titanium",.001)
        # Forward livery is on a tangent pad with a real attachment to the curved skin.
        o=shell(p,0,4,.63,.050)
        width=1.34
        skin.box(o,(width,.096,.335),"Pearl",.035,(X,Y,Z))
        skin.label("O D Y S S E Y",o+Y*.055+Z*.039,-X,Z,.167,"Graphite")
        skin.label(f"E X P L O R E R    /    G {g}",o+Y*.056-Z*.092,-X,Z,.051,"Graphite")
        if g>=3:
            for a in (-58,58):
                d,t=radial(a),tangent(a)
                o=shell(p,a,4,.57,.055)
                skin.box(o,(.48,.068,.47),"Pearl",.036,(t,d,Z))
                skin.label(f"0{g}",o+d*.040,-t,Z,.29,"Graphite")
                for k in range(3):
                    m=o+d*.042+t*(k-1)*.068-Z*.16
                    skin.beam(m,m+t*.035+Z*.045,.021,.008,"Orange",d)
    for a in (-82,82,150,-150):
        d,t=radial(a),tangent(a)
        o=shell(p,a,5,.47,.043)
        lens(nav,o,d,t,"Cyan" if a>0 else "Amber",.23+.05*(g-2))
        if g>=3:
            marker=shell(p,a,2,.55,.065)
            lens(nav,marker,d,t,"TaskLight",.41)
    propulsion(g,p,lod,add,fixed)
    # Keep the interface dimensions and inherited lock/hinge kinematics.
    parts={}
    def capture(n,c,pivot=(0,0,0)):
        obj=add(n,c,pivot);parts[n]=obj;return obj
    airlock(lod,capture)
    hatch=parts["EntryHatch"]
    for s in (-1,1):
        for edge in (-1,1):
            z=DECK+1.07
            hatch.beam((s*.51,PORT_Y-.079+edge*.108,z-.74),(s*.51,PORT_Y-.079+edge*.108,z+.73),.047,.035,"Titanium",Y)
    if lod<2:
        hatch.label(f"G{g}  /  CREW ACCESS",(0,PORT_Y-.20,DECK+.72),X,Z,.075,"Graphite")
    for sign in (-1,1):
        parts["AirlockLiner"].box((sign*.728,-2.47,DECK+1.91),(.022,1.00,.044),"TaskLight",.006)
        if g>=3:
            # Hinge-side service cover and recessed dog-release housings.
            panel=parts["HatchFrame"]
            panel.box((sign*.81,PORT_Y-.10,DECK+1.06),(.115,.12,1.89),"Graphite",.038)
            panel.box((sign*.81,PORT_Y-.174,DECK+1.42),(.060,.028,.39),"Pearl",.014)
            panel.box((sign*.81,PORT_Y-.177,DECK+1.72),(.042,.020,.13),"Cyan",.008)
        if g==4:
            liner=parts["AirlockLiner"]
            # Flush, radiused inner reveals protect the seal while retaining the clear aperture.
            path=[Vector((sign*.725,-2.26,DECK+.10)),Vector((sign*.725,-2.26,DECK+1.72)),
                  Vector((sign*.63,-2.26,DECK+1.92)),Vector((sign*.44,-2.26,DECK+2.025))]
            for start,end in zip(path,path[1:]):
                liner.beam(start,end,.047,.064,"Pearl",Y)
            liner.beam(path[2]+Y*.04,path[3]+Y*.04,.027,.017,"TaskLight",Y)
            hatch.box((sign*.46,PORT_Y-.201,DECK+1.37),(.083,.022,.19),"Graphite",.015)
            hatch.box((sign*.46,PORT_Y-.214,DECK+1.39),(.036,.012,.080),"Amber",.006)

def propulsion(g,p,lod,add,fixed):
    bay=add("ThrustFrame","PROPULSION")
    bay.lathe((0,0,1.47),Z,[(0,2.39),(.12,2.52),(.31,2.42),(.34,2.18)],"Thermal")
    for z,h,r in ((1.90,2.10,2.32),(4.12,1.74,2.25)):
        if g!=4 or lod<2:
            bay.lathe((0,0,z),Z,[(0,r*.67),(.20,r*.92),(.34,r),(h-.27,r),(h-.10,r*.90),(h,r*.67)],"Titanium")
    for i,a in enumerate((0,120,240),1):
        d,t=radial(a),tangent(a)
        pivot=d*1.28+Z*1.60
        bell=add(f"MainEngine{i}","PROPULSION",pivot)
        o=d*p["engine"]
        radius=.66+.012*(g-2)
        bell.lathe(o,Z,[(.41,radius),(.46,radius+.012),(.56,radius-.040),(.78,.50),(1.03,.335),(1.28,.205),
                       (1.40,.27),(1.48,.32),(1.49,.23),(1.29,.165),(.97,.31),(.66,.49),(.41,radius-.045)],"HotMetal",closed=True)
        bell.lathe(o,Z,[(1.44,.295),(1.49,.34),(1.62,.34),(1.67,.27)],"Titanium")
        for z,r in ((.46,radius+.013),(.57,radius-.044),(1.37,.27)):
            bell.lathe(o,Z,[(z,r),(z+.026,r-.006),(z+.026,r-.025),(z,r-.017)],"Graphite",closed=True)
        # Annular heat shield around the gimbal travel envelope, open below.
        shield=.74+.055*(g-2)
        bay.lathe(o,Z,[(.93,shield),(1.02,shield+.04),(1.44,shield+.13),(1.59,shield+.095),
                       (1.61,shield+.016),(1.40,shield+.030),(.98,shield-.056),(.93,shield-.046)],"Thermal",closed=True)
        if g>=3:
            for s in (-1,1):
                tapered(bay,[(d*1.88+t*s*.54+Z*1.04,.18,.19),(d*1.91+t*s*.54+Z*1.39,.23,.31),
                              (d*2.09+t*s*.54+Z*1.70,.21,.34)],t,d,"Graphite")
        if g==4:
            # Three open scallops wrap the gimbal carriers, with clearance to the nozzle skirt.
            bay.lathe(o,Z,[(.85,.86),(.93,.92),(1.13,1.02),(1.48,1.07),
                          (1.49,1.02),(1.13,.96),(.94,.864),(.85,.832)],"HotMetal",closed=True)
            tapered(bay,[(d*1.99+Z*.98,.12,.064),(d*2.13+Z*1.30,.30,.10),
                         (d*2.28+Z*1.62,.38,.13)],t,d,"Graphite")
        for s in (-1,1):
            bay.beam(o+t*s*.35+Z*1.51,d*2.23+t*s*.49+Z*1.81,.14,.13,"Titanium")
    for i,a in enumerate((47,133,227,313),1):
        d,t=radial(a),tangent(a)
        pivot=d*3.12+Z*2.84
        foot=d*p["foot"]+Z*.095
        fixed.box(pivot-d*.19,(.86,.49,.67),"Graphite",.09,(t,d,Z))
        fixed.rod(pivot-t*.46,pivot+t*.46,.166,"Titanium")
        if g==4:
            # Fixed upper cheek and separate moving lower blade share a trunnion seam.
            # The fairing widens towards the load-spreading bulkhead, then feathers into the skin.
            cheek=[(pivot+d*.19-Z*.17,.23,.18),(pivot+d*.31+Z*.20,.41,.25),
                   (pivot+d*.30+Z*.81,.46,.29),(pivot+d*.26+Z*1.43,.35,.21),
                   (pivot+d*.26+Z*2.25,.10,.10)]
            tapered(fixed,cheek,t,d,"Ceramic")
            tapered(fixed,[(pivot+d*.51+Z*.24,.23,.055),(pivot+d*.56+Z*.64,.26,.045),
                           (pivot+d*.49+Z*.94,.13,.030)],t,d,"Graphite")
            if lod<2:
                for k in range(3):
                    m=pivot+d*(.57-.007*k)+Z*(.42+.10*k)
                    fixed.beam(m-t*.13,m+t*.13,.028,.020,"Titanium",d)
        for s in (-1,1):
            fixed.beam(pivot+t*s*.37-Z*.23,pivot-d*.21+t*s*.37+Z*.64,.135,.25,"Pearl",t)
        leg=add(f"LandingLeg{i}","LANDING_GEAR",pivot)
        leg.motion=("rotate",t,146)
        knee=pivot.lerp(foot,.51)+d*(.12+.045*(g-2))
        leg.rod(pivot-d*.08,knee,.118,"Thermal")
        leg.rod(knee,foot+Z*.16,.072,"Titanium")
        for s in (-1,1):
            u=pivot+t*s*.27
            v=knee+t*s*.18
            end=foot+Z*.16+t*s*.19
            leg.beam(u,v,.14,.18,"Titanium",t)
            leg.beam(v,end,.11,.13,"Graphite",t)
            leg.rod(v-t*.10,v+t*.10,.129,"Titanium")
        # Stressed-skin landing blade covers the upper shock and transfers load to the trunnion.
        sections=[(pivot,.37,.18),(pivot.lerp(knee,.20)+d*.075,.35,.20),(knee+d*.04,.23,.128)]
        if g>=3:sections.append((knee.lerp(foot,.57),.16,.091))
        tapered(leg,sections,t,d,"Ceramic")
        if g>=3:
            leg.beam(knee-d*.14,foot+Z*.16-d*.09,.13,.12,"Titanium",t)
            leg.rod(foot-t*.29+Z*.15,foot+t*.29+Z*.15,.102,"Graphite")
        if g==4:
            tapered(leg,[(knee+d*.12+Z*.06,.25,.14),(knee.lerp(foot,.46)+d*.11,.22,.12),
                          (foot+d*.065+Z*.22,.166,.084)],t,d,"Pearl")
            tapered(leg,[(foot+Z*.047,.49,.41),(foot+Z*.098,.47,.40),
                          (foot-d*.040+Z*.18,.30,.24)],t,d,"Graphite")
        leg.box(foot,(.67+.035*(g-2),.64,.19),"Graphite",.075,(t,d,Z),True)
        leg.box(foot+Z*.113,(.43,.42,.075),"Pearl",.029,(t,d,Z))
    rcs=add("RCSManifolds","PROPULSION")
    for a in ((61,119,241,299) if g==4 else (57,123,237,303)):
        for j,v,vertical in ((2,.38,-1),(8,.35,1)):
            # The flagship separates upper and lower banks azimuthally to clear the
            # shoulder heat loop and locates the upper bank closer to the nose ring.
            pos=a+(7 if a in (61,241) else -7) if g==4 and vertical>0 else a
            d,t=radial(pos),tangent(pos)
            o=shell(p,pos,j,.67 if g==4 and vertical>0 else v,.008 if g==2 else -.024)
            if g>=3:
                # Flanged insert seats inside the thermal service panel.
                tapered(rcs,[(o-Z*.29,.19,.035),(o-Z*.16,.36,.085),(o+Z*.17,.34,.082),(o+Z*.29,.16,.035)],t,d,"Pearl")
            # Cluster exits are canted clear of the shell and arranged in opposing banks.
            tapered(rcs,[(o-Z*.23,.19,.070),(o-Z*.12,.30,.120),(o+Z*.14,.27,.115),(o+Z*.24,.15,.060)],t,d,"Graphite")
            for side in (-1,1):
                axis=(d*.67+t*side*.74).normalized()
                mouth=o+t*side*.18+d*.095
                rings=[(0,.075),(.085,.100),(.100,.103),(.100,.077),(.025,.043),(0,.047)]
                if g==4 and lod>=2:
                    rcs.lathe(mouth,axis,[rings[i] for i in (0,2,3,4)],"HotMetal",8 if lod==2 else 6,closed=True)
                else:
                    rcs.lathe(mouth,axis,rings,"HotMetal",closed=True)
            axis=(Z*vertical*.72+d*.70).normalized()
            mouth=o+d*.095+Z*vertical*.115
            rings=[(0,.063),(.084,.085),(.09,.085),(.09,.064),(.015,.035),(0,.038)]
            if g==4 and lod>=2:
                rcs.lathe(mouth,axis,[rings[i] for i in (0,2,3,4)],"Titanium",8 if lod==2 else 6,closed=True)
            else:
                rcs.lathe(mouth,axis,rings,"Titanium",closed=True)

def tapered(part,sections,t,d,mat):
    verts=[]
    outline=((-1,-.42),(-.68,-1),(.68,-1),(1,-.42),(1,.47),(.65,1),(-.65,1),(-1,.47))
    for o,width,depth in sections:
        verts.extend(o+t*x*width+d*y*depth for x,y in outline)
    n=len(outline)
    faces=[tuple(reversed(range(n))),tuple(range(len(verts)-n,len(verts)))]
    for j in range(len(sections)-1):
        faces.extend((j*n+k,j*n+(k+1)%n,(j+1)*n+(k+1)%n,(j+1)*n+k) for k in range(n))
    part.solid(verts,faces,mat)
