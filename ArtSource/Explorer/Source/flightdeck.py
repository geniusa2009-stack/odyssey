"""Crew furniture, instruments and hand controls; dimensions use the shared pressure deck datum."""
from math import cos, sin, pi
from meshkit import Vector, X, Y, Z, DEG
from structure import DECK

SEAT_X,SEAT_Y=-.76,.92
PILOT_EYE=(SEAT_X,SEAT_Y-.10,DECK+1.25)
CONTROL_ACTIONS=("Power","Ignition","RCS","Gear","Mode","Autopilot","Emergency","Lights","Communications","Camera")

def build(lod,add):
    z=DECK
    services=add("SystemsLockers","CREW_SYSTEMS")
    passage=add("EntryCorridor","INTERIOR")
    lighting=add("CabinLuminaires","LIGHTS")
    for s in (-1,1):
        for i,y in enumerate((-1.53,-.97,-.41)):
            # Clear central gallery. The cabinet backs carry power, ECS and mission stowage.
            x=s*(1.52 if i==0 else 1.68)
            services.box((x,y,z+.83),(.72,.53,1.66),"Graphite",.045,collide=True)
            inside=x-s*.37
            for h,dy in ((.44,.48),(1.19,.46)):
                services.box((inside,y,z+h),(.046,dy,.65),"Pearl",.024)
                services.box((inside-s*.032,y+.12,z+h+.18),(.045,.10,.049),"Titanium",.01)
            if lod<2:
                services.label(("ECS","PWR","MED")[i] if s<0 else ("TOOLS","NAV","STOW")[i],
                               (inside-s*.037,y,z+1.22),-s*Y,Z,.062,"Graphite")
                for k in range(4):
                    services.box((inside-s*.032,y,z+.23+k*.043),(.012,.27,.013),"Graphite",0)
        passage.beam((s*.92,-1.71,z+2.10),(s*1.42,-.34,z+2.10),.10,.14,"Titanium")
        passage.box((s*.97,-1.37,z+1.08),(.07,.66,.07),"Graphite",.02)
        for sy in (-2.49,-1.13,-.28,.63):
            lighting.box((s*.62,sy,z+2.15),(.19,.45,.07),"Graphite",.025)
            lighting.box((s*.62,sy,z+2.104),(.12,.355,.022),"TaskLight",.015)
    for i in range(2):
        o=Vector((1.74,-.20+i*.48,z+1.58))
        services.lathe(o,Z,[(0,.115),(.06,.145),(.39,.145),(.45,.088),(.49,.05)],"Titanium")
        services.lathe(o,Z,[(.18,.15),(.23,.15)],"Graphite")
    for idx,x in enumerate((SEAT_X,-SEAT_X)):
        seat=add(("PilotSeat","CopilotSeat")[idx],"COCKPIT",(x,SEAT_Y,z))
        seat.box((x,SEAT_Y,z+.10),(.49,.70,.12),"Titanium",.03,collide=True)
        for sign in (-1,1):
            seat.box((x+sign*.204,SEAT_Y,z+.22),(.070,.57,.14),"Graphite",.025)
            for fore in (-.22,.22):
                seat.rod((x+sign*.215,SEAT_Y+fore,z+.27),(x+sign*.22,SEAT_Y+fore+.07,z+.46),.042,"Titanium",12)
        seat.box((x,SEAT_Y,z+.44),(.57,.55,.11),"Ceramic",.05,collide=True)
        seat.box((x,SEAT_Y+.014,z+.519),(.495,.47,.078),"Rubber",.036)
        back=Vector((0,-sin(12*DEG),cos(12*DEG)))
        normal=Vector((0,cos(12*DEG),sin(12*DEG)))
        origin=Vector((x,SEAT_Y-.235,z+.49))
        for t,width,depth,height,offset,mat in ((.39,.56,.105,.77,0,"Ceramic"),(.36,.46,.085,.66,.09,"Rubber"),
               (.80,.38,.14,.24,0,"Graphite"),(.81,.30,.085,.17,.10,"Rubber")):
            seat.box(origin+back*t+normal*offset,(width,depth,height),mat,.039,(X,normal,back),collide=(mat=="Ceramic"))
        for s in (-1,1):
            seat.box((x+s*.281,SEAT_Y+.01,z+.71),(.095,.35,.095),"Graphite",.035)
            seat.beam(origin+back*.66+X*s*.15+normal*.14,Vector((x+s*.06,SEAT_Y-.10,z+.55)),.048,.014,"Belt",X)
            seat.beam((x+s*.23,SEAT_Y+.05,z+.56),(x+s*.038,SEAT_Y+.012,z+.58),.048,.016,"Belt",Z)
        seat.box((x,SEAT_Y+.012,z+.597),(.085,.064,.035),"Titanium",.009)
        if lod<2:
            seat.label(("P 1","P 2")[idx],origin+back*.44-normal*.059,X,back,.083,"Graphite")
            for side in (-1,1):
                seat.box(origin+back*.24-normal*.062+X*side*.18,(.027,.014,.24),"Graphite",.004)

    console=add("InstrumentStructure","COCKPIT")
    console.box((0,1.84,z+.855),(2.42,.37,.23),"Graphite",.065,collide=True)
    for x in (-1.02,1.02):
        console.beam((x,1.94,z+.03),(x,1.86,z+.82),.11,.13,"Titanium")
        console.box((x,1.86,z+.67),(.20,.29,.22),"Pearl",.035)
    # Three 0.37 x 0.23 m active areas on a sloped instrument beam below the sill.
    up=Vector((0,.39,.921)).normalized()
    toward=X.cross(up).normalized()
    for i,x in enumerate((-.71,0,.71)):
        screen=add(("FlightDisplay","NavigationDisplay","SystemsDisplay")[i],"COCKPIT")
        o=Vector((x,1.65,z+.931))
        screen.box(o,(.525,.082,.33),"Graphite",.027,(X,-toward,up))
        screen.box(o+toward*.050,(.425,.012,.248),"Screen",.015,(X,-toward,up))
        p=o+toward*.060
        def mark(xp,yp,w,h,mat="Cyan"):
            screen.box(p+X*xp+up*yp,(w,.0018,h),mat,0,(X,-toward,up))
        if lod<3:
            screen.label(("01   FLIGHT","02   NAV","03   SYSTEMS")[i],p+up*.092-X*.18,X,up,.023,"TaskLight","LEFT")
            if i==0:
                for n in range(-2,3):
                    mark(0,n*.026,.12 if n==0 else .034,.003)
                for s in (-1,1):
                    for k in range(5): mark(s*.176,(k-2)*.026,.022 if k%2==0 else .013,.002)
            elif i==1:
                for radius in (.041,.073):
                    for k in range(20 if lod==0 else 10):
                        a=2*pi*k/(20 if lod==0 else 10)
                        mark(cos(a)*radius,sin(a)*radius,.0035,.0035)
                mark(0,0,.014,.003)
            else:
                for k in range(4):
                    mark(-.147,.039-k*.026,.034,.005,"TaskLight")
                    mark(.012,.039-k*.026,.131-.017*k,.007)
        for s in (-1,1):
            for k in range(3 if lod<2 else 1):
                screen.box(o+X*s*.236+up*(.063-.056*k)+toward*.050,(.022,.017,.028),"Titanium",.004,(X,-toward,up))
    side=add("SwitchPanels","CONTROLS")
    # The physical controls are carried by the seat-frame outriggers.
    for x in (-1.113,-.405,.405,1.113):
        side.box((x,1.045,z+.643),(.158,.52,.16),"Graphite",.034,collide=True)
        side.beam((x,.94,z+.31),(x,1.14,z+.59),.059,.073,"Titanium")
    stick=add("RotationStick","CONTROLS",(-.405,1.18,z+.726))
    stick.motion=("rotate",X,16)
    for item,x in ((stick,-.405),(add("TranslationStick","CONTROLS",(-1.113,1.16,z+.726)),-1.113)):
        if item!=stick: item.motion=("rotate",X,12)
        o=item.pivot
        item.lathe(o,Z,[(0,.059),(.028,.056),(.06,.036),(.135,.032),(.175,.043),(.209,.042),(.219,.032)],"Rubber",16 if lod<2 else 8)
        item.rod(o+Z*.209,o+Z*.226,.021,"Orange",10)
        side.lathe(o-Z*.014,Z,[(0,.069),(.019,.065),(.026,.054)],"Titanium",16)
    lever=add("Throttle","CONTROLS",(-1.113,.89,z+.726))
    lever.motion=("rotate",X,-43)
    o=lever.pivot
    lever.beam(o,o+Z*.12+Y*.028,.034,.04,"Titanium")
    lever.rod(o-X*.060+Z*.128+Y*.028,o+X*.060+Z*.128+Y*.028,.033,"Orange",12)
    for i,name in enumerate(CONTROL_ACTIONS):
        # Five switches to either side of centre, in the pilot's forward reach.
        x=SEAT_X+(i%5-2)*.104
        y=1.43+(i//5)*.105
        o=Vector((x,y,z+.724+(i//5)*.027))
        if i%5==2:
            side.box(o-Z*.048,(.555,.105,.077),"Graphite",.014)
        sw=add("Control"+name,"CONTROLS",o)
        sw.motion=("rotate",X,24)
        sw.rod(o,o+Z*.050+Y*.013,.011,"Titanium",10)
        finish="Orange" if name in ("Ignition","Emergency") else "Pearl"
        sw.box(o+Z*.048+Y*.013,(.038,.026,.025),finish,.006)
        if name in ("Emergency","Ignition"):
            for s in (-1,1): side.box(o+X*s*.037+Z*.018,(.010,.075,.060),"Orange",.004)
        if lod<3:
            side.label(("PWR","ENG","RCS","GEAR","MODE","AUTO","CUT","LAMP","COM","CAM")[i],
                       o-Y*.029-Z*.003,X,Y,.013,"TaskLight")
    overhead=add("OverheadControls","CONTROLS")
    overhead.box((0,1.87,z+2.013),(1.56,.45,.095),"Graphite",.040)
    for i in range(7 if lod<2 else 3):
        x=(i-(3 if lod<2 else 1))*.175
        overhead.box((x,1.86,z+1.955),(.145,.30,.023),"Titanium",.008)
        for j in range(2):
            overhead.rod((x,1.79+j*.11,z+1.946),(x,1.80+j*.11,z+1.918),.014,"Graphite",8)
    if lod<2:
        overhead.label("CABIN   /   AUXILIARY",(0,1.64,z+2.008),X,Z,.035,"TaskLight")
