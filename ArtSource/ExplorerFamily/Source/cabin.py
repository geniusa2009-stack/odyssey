"""Crew stations derived around the certified deck, seat rails and controller reach envelope."""
from math import pi,sin,cos
from mathutils import Vector
from meshkit import X,Y,Z
from structure import DECK
from flightdeck import build as first_deck,CONTROL_ACTIONS,SEAT_X,SEAT_Y

def clear(part):
    for data in (part.vertices,part.faces,part.slots,part.smooth,part.colliders):data.clear()

def formed_beam(part,stations,mat):
    # Each station gives the centre, fore-aft depth and height of a folded instrument carrier.
    verts=[]
    for x,y,z,depth,height in stations:
        for d,h in ((-.5,-.27),(-.5,.24),(-.30,.50),(.45,.50),(.50,-.32),(.26,-.50),(-.26,-.50)):
            verts.append(Vector((x,y+d*depth,z+h*height)))
    n=7
    faces=[tuple(reversed(range(n))),tuple(range(len(verts)-n,len(verts)))]
    for j in range(len(stations)-1):
        faces.extend((j*n+k,j*n+(k+1)%n,(j+1)*n+(k+1)%n,(j+1)*n+k) for k in range(n))
    part.solid(verts,faces,mat)

def build(g,lod,add):
    parts={}
    def capture(name,category,pivot=(0,0,0)):
        part=add(name,category,pivot)
        parts[name]=part
        return part
    first_deck(lod,capture)
    z=DECK
    for name in ("SystemsLockers","EntryCorridor","CabinLuminaires","InstrumentStructure","FlightDisplay",
                 "NavigationDisplay","SystemsDisplay","OverheadControls"):
        clear(parts[name])
    rack=parts["SystemsLockers"]
    aisle=parts["EntryCorridor"]
    lights=parts["CabinLuminaires"]
    for s in (-1,1):
        for i,y in enumerate((-1.36,-.74,-.12)):
            x=s*(1.51+i*.09)
            rack.box((x,y,z+.82),(.58,.59,1.60),"Graphite",.060,collide=True)
            face=x-s*.30
            # Quick-change cassettes leave a continuous central aisle for a suited crew member.
            for h,height in ((.52,.82),(1.26,.57)):
                rack.box((face,y,z+h),(.055,.545,height),"Pearl" if i!=1 else "Ceramic",.045)
                rack.box((face-s*.035,y-.15,z+h+.11),(.025,.15,.039),"Graphite",.007)
            if lod<2:
                tag=(("ECS","POWER","MED"),("COMMS","NAV","STOW"))[s>0][i]
                rack.label(tag,(face-s*.038,y,z+1.35),-s*Y,Z,.054,"Graphite")
                rack.box((face-s*.033,y+.17,z+.99),(.014,.075,.019),"Cyan",.003)
        rail=[Vector((s*.91,-1.73,z+2.11)),Vector((s*1.19,-1.08,z+2.18)),
              Vector((s*1.49,-.30,z+2.15)),Vector((s*1.56,.69,z+2.11))]
        for u,v in zip(rail,rail[1:]):
            aisle.beam(u,v,.12,.13,"Pearl",X)
            lights.beam(u-Z*.058,v-Z*.058,.046,.027,"TaskLight" if g>2 else "Cyan",X)
        aisle.beam((s*1.04,-1.36,z+.98),(s*1.19,-.80,z+.98),.052,.057,"Titanium",X)
        if g==4:
            # One replaceable ceiling light guide per side, with a recessed ECS return beside it.
            path=[Vector((s*.53,-2.80,z+2.10)),Vector((s*.61,-1.72,z+2.14)),
                  Vector((s*.85,-.84,z+2.19)),Vector((s*1.03,.38,z+2.16))]
            for start,end in zip(path,path[1:]):
                aisle.beam(start,end,.095,.056,"Graphite",Z)
                lights.beam(start-Z*.030,end-Z*.030,.032,.012,"TaskLight",Z)
            for j in range(4 if lod<2 else 2):
                y=-1.52+.30*j
                rack.box((s*1.23,y,z+1.72),(.062,.235,.037),"Graphite",.007)
        else:
            for y in (-2.61,-1.98,-.86,.40):
                lights.box((s*.54,y,z+2.11),(.086,.34,.025),"TaskLight",.007)
    overhead=parts["OverheadControls"]
    overhead.box((0,1.72,z+2.075),(1.40,.30,.105),"Pearl",.047)
    overhead.box((0,1.70,z+2.010),(1.20,.245,.045),"Graphite",.016)
    for i in range(5 if g==2 else 3):
        x=(i-(2 if g==2 else 1))*.196
        overhead.box((x,1.69,z+1.98),(.132,.125,.028),"Titanium",.009)
        overhead.box((x,1.65,z+1.958),(.063,.037,.023),"Orange" if i==0 else "Pearl",.006)
    for i,key in enumerate(("PilotSeat","CopilotSeat")):
        seat=parts[key]
        x=(SEAT_X,-SEAT_X)[i]
        for s in (-1,1):
            low=Vector((x+s*.251,SEAT_Y-.247,z+.50))
            shoulder=Vector((x+s*.245,SEAT_Y-.366,z+1.09))
            seat.beam(low,shoulder,.075,.068,"Pearl",X)
            if g>=3:
                seat.beam(shoulder,(x+s*.167,SEAT_Y-.414,z+1.36),.085,.072,"Graphite",X)
            if g==4:
                outline=[(s*.26,-.03,.50),(s*.27,-.28,.51),(s*.27,-.43,1.00),
                         (s*.22,-.46,1.23),(s*.20,-.37,1.20),(s*.22,-.20,.76)]
                inner=[Vector((x+u,SEAT_Y+v,z+w)) for u,v,w in outline]
                seat.prism(inner,[point+X*s*.026 for point in inner],"Ceramic")
        seat.box((x,SEAT_Y-.32,z+.75),(.31,.075,.36),"Graphite",.038)
    console=parts["InstrumentStructure"]
    run=[(-1.26,1.70,.88),(-.86,1.83,.85),(0,1.89,.83),(.86,1.83,.85),(1.26,1.70,.88)]
    for left,right in zip(run,run[1:]):
        start=Vector((left[0],left[1],z+left[2]))
        end=Vector((right[0],right[1],z+right[2]))
        console.beam(start,end,.30,.19,"Graphite",Z)
    for s in (-1,1):
        console.beam((s*.99,2.02,z+.09),(s*.84,1.84,z+.83),.13,.15,"Pearl",X)
        console.box((s*.95,1.96,z+.43),(.18,.19,.46),"Graphite",.036)
        console.box((s*.94,1.89,z+.33),(.24,.26,.065),"Titanium",.018)
    console.box((0,1.83,z+.845),(2.42,.32,.16),"Graphite",.041,collide=True)
    if g==3:
        # A continuous binnacle ties three optical units into one bus and
        # keeps their lower readout line in the same pilot-eye sight line.
        for s in (-1,1):
            lip=[Vector((0,1.86,z+1.106)),Vector((s*.71,1.83,z+1.106)),
                 Vector((s*1.13,1.70,z+1.065)),Vector((s*1.36,1.44,z+.919))]
            for u,v in zip(lip,lip[1:]):
                console.beam(u,v,.11,.056,"Graphite",Z)
                console.beam(u+Z*.024,v+Z*.024,.029,.016,"Pearl",Z)
            console.beam((s*1.29,1.48,z+.82),(s*1.15,1.77,z+.99),.15,.11,"Pearl",Z)
    if g==4:
        # A single cast dashboard cradle sweeps back beside the two seats. Three optical
        # cartridges are separately serviceable from below. Keep the brow behind the glass.
        stations=[(-1.62,1.26,.73,.19,.20),(-1.44,1.66,.79,.22,.22),(-1.16,1.95,.82,.24,.22),
                  (-.73,2.00,.84,.26,.22),(0,2.03,.83,.27,.21),(.73,2.00,.84,.26,.22),
                  (1.16,1.95,.82,.24,.22),(1.44,1.66,.79,.22,.22),(1.62,1.26,.73,.19,.20)]
        formed_beam(console,[(x,y,z+h,d,b) for x,y,h,d,b in stations],"Pearl")
        formed_beam(console,[(x,y-.036,z+h+.069,d+.016,.115) for x,y,h,d,b in stations],"Graphite")
        formed_beam(console,[(x,y+.085,z+h+.191,d*.54,.055) for x,y,h,d,b in stations],"Graphite")
        for s in (-1,1):
            console.beam((s*1.37,1.44,z+.65),(s*1.60,1.21,z+.72),.068,.065,"Titanium",Z)
    up=Vector((0,.39,.921)).normalized()
    toward=X.cross(up).normalized()
    widths={2:(.55,.54,.55),3:(.63,.68,.63),4:(.66,.73,.66)}[g]
    for i,key in enumerate(("FlightDisplay","NavigationDisplay","SystemsDisplay")):
        display=parts[key]
        x=(i-1)*.71
        o=Vector((x,1.65,z+.934))
        width=widths[i]
        ht=.333 if g==2 else .352
        display.box(o,(width,.083,ht),"Titanium" if g==2 else "Graphite",.028,(X,-toward,up))
        display.box(o+toward*.047,(width-.029,.020,ht-.029),"Graphite",.014,(X,-toward,up))
        display.box(o+toward*.061,(width-.067,.010,ht-.061),"Screen",.013,(X,-toward,up))
        base=o+toward*.069
        def mark(x,y,w,h,material="Cyan"):
            display.box(base+X*x+up*y,(w,.0018,h),material,0,(X,-toward,up))
        if lod<3:
            display.label(("ATT   /   FLIGHT","NAV   /   TRACK","PROP   /   SYS")[i],base-X*(width*.5-.052)+up*.103,
                          X,up,.021 if g==2 else .023,"TaskLight","LEFT")
            if i==0:
                for k in range(-2,3):
                    mark(-.037,k*.027,.179 if not k else .042,.004 if not k else .0027)
                for side in (-1,1):
                    for k in range(5):mark(side*(width*.5-.069),(k-2)*.022,.024 if k%2==0 else .014,.003)
                mark(-.037,.007,.022,.005,"Orange")
            elif i==1:
                for radius in (.035,.067):
                    for k in range(24 if lod==0 else 12):
                        th=2*pi*k/(24 if lod==0 else 12)
                        mark(-.029+cos(th)*radius,sin(th)*radius,.0034,.0034)
                mark(-.029,0,.029,.0035)
                for k in range(3):mark(.13,.035-k*.030,.041,.004,"TaskLight")
            else:
                for k in range(4):
                    mark(-width*.30,.045-k*.030,.040,.005,"TaskLight")
                    mark(-.008,.045-k*.030,.13-k*.016,.008)
                    mark(.143,.045-k*.030,.012,.007,"Orange" if k==3 else "TaskLight")
            if g>=3 and lod<2:
                for k in range(4):mark((k-1.5)*.086,-.112,.056,.005,"TaskLight")
            if g==4:
                # An etched bank-reference arc and flight-path index, track vector, and
                # independent pressure column give each instrument its own visual grammar.
                if i==0:
                    count=20 if lod<2 else 10
                    for k in range(count):
                        ang=pi*(.15+.70*k/(count-1))
                        point=base-X*.037+X*(.102*cos(ang))+up*(.080*sin(ang))
                        mark((point-base).dot(X),(point-base).dot(up),.004,.009 if k%4==0 else .003)
                elif i==1:
                    tip=base-X*.012+up*.063
                    display.beam(base-X*.029,tip,.005,.002,"Amber",toward)
                else:
                    for k in range(5):mark(.225,-.060+k*.023,.016,.013,"Cyan" if k<4 else "Graphite")
    if g>=3:
        # Selected functions move from ten separate mechanical handles to two
        # tactile membrane-key banks. Ignition, power and cutoff remain physical.
        side=parts["SwitchPanels"]
        clear(side)
        for x in (-1.113,-.405,.405,1.113):
            side.box((x,1.045,z+.647),(.165,.53,.157),"Graphite",.041,collide=True)
            side.beam((x,.94,z+.34),(x,1.15,z+.60),.068,.082,"Pearl",X)
        for row in range(2):
            side.box((SEAT_X,1.43+row*.105,z+.69+row*.027),(.584,.112,.072),"Graphite",.019)
        if g==4:
            # Tactile rail bridges the two banks below the MFD and gives the gloved hand a rest.
            formed_beam(side,[(SEAT_X+dx,1.35+abs(dx)*.08,z+.660,.075,height)
                              for dx,height in ((-.325,.049),(-.25,.056),(0,.056),(.25,.056),(.325,.049))],"Pearl")
            for x in (-1.113,-.405):
                o=Vector((x,1.17,z+.724))
                side.lathe(o,Z,[(0,.073),(.013,.073),(.033,.049),(.035,.045),(.014,.057),(0,.061)],
                           "Graphite",16 if lod<2 else 8,closed=True)
        if lod<2:
            for i,tag in enumerate(("PWR","IGN","RCS","GEAR","TRIM","AUTO","CUT","LGT","COM","CAM")):
                o=parts["Control"+CONTROL_ACTIONS[i]].pivot
                side.label(tag,o-Y*.032+Z*.003,X,Y,.012,"TaskLight")
        for i,name in enumerate(CONTROL_ACTIONS):
            if name in ("Power","Ignition","Emergency"):
                o=parts["Control"+name].pivot
                for s in (-1,1):
                    side.box(o+X*s*.033+Z*.018,(.009,.060,.056),"Orange" if name=="Emergency" else "Titanium",.003)
                if g==4 and name=="Emergency":
                    side.rod(o-X*.033+Y*.024+Z*.042,o+X*.033+Y*.024+Z*.042,.006,"Orange",8)
                continue
            switch=parts["Control"+name]
            clear(switch)
            o=switch.pivot
            switch.box(o+Z*.014,(.061,.053,.025),"Graphite",.008)
            switch.box(o+Z*.029,(.046,.038,.010),"Pearl",.004)
            switch.box(o+Z*.035,(.022,.006,.002),"Cyan",0)
