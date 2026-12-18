"""Generate a continuous, fictional 2.048 km survey. The LOLA preview supplies form, not metric heights."""
import numpy as np, json, sys
from pathlib import Path
from PIL import Image
d=Path(sys.argv[1])
with Image.open(d/'dem.tif') as im:
    assert im.format=='JPEG' and im.size==(1280,640)
    lola=np.asarray(im,dtype=float)[:,:,0]
Y,X=np.mgrid[-1024:1025:4,-1024:1025:4]
def sample(a,x,y):
    i=np.floor(x).astype(int);j=np.floor(y).astype(int)
    f=x-i;g=y-j
    return ((1-f)*a[j,i]+f*a[j,i+1])*(1-g)+((1-f)*a[j+1,i]+f*a[j+1,i+1])*g
def fade(t):
    t=t.clip(0,1)
    return t*t*(3-2*t)
def mound(x,y,w,h):
    return np.exp(-((X-x)/w)**2-((Y-y)/h)**2)
rng=np.random.default_rng(110983)
Z=(sample(lola,X*.110+1044,Y*.110+357)-98)*1.55
noise=0.
for pitch,height in [(94,17),(38,7),(16,2.4),(8,.88),(4,.28)]:
    r=rng.standard_normal((540,540))
    noise+=height*sample(r,(X+1024)/pitch,(Y+1024)/pitch)
Z+=noise
# Broken southern wall, two parallel graben shoulders, and a lower dust catchment
Z+=139*mound(232,-278,268,83)+89*mound(-205,-365,185,161)+112*mound(-460,80,115,315)
Z+=127*mound(-170,385,95,220)+74*mound(490,227,105,145)-50*mound(100,258,165,110)
rift=np.abs(Y+107+42*np.sin(X*.013))
Z+=mound(393,-135,260,161)*(61*fade((rift-24)/38)-29)
for x,y,R in [(45,495,151),(370,510,78),(-360,-235,82),(-140,132,55),(550,122,87),(702,-390,130),(-66,238,35),(572,386,60)]:
    t=np.hypot(X-x,Y-y)/R
    Z+=R*(.27*np.exp(-((t-1)/.18)**2)-.35*np.exp(-(t/.78)**4))
# Keep the basin and forward compound level, then feather into rolling flanks.
clear=np.minimum(np.hypot(X.clip(max=0),Y)-39,np.hypot(X-365,Y)-58)
lane=np.hypot(X-X.clip(-28,430),Y)
edge=fade((np.minimum(clear,lane-22))/95)
Z=Z*edge
# Two landing ellipses, MANTIS and science walkways on the south side
Z*=fade((np.hypot(X+39,Y)-41)/51)
Z*=fade((np.hypot(X-175,Y-41)-17)/62)
Z+=92*mound(709,-54,120,108)
Z*=fade((np.hypot(X-X.clip(324,444),Y)-29)/62)
# Keep all LOD boundaries coincident by decimating their edge profiles in common.
for i in range(0,513,64):
    ids=np.arange(513)
    Z[i,:]=np.interp(ids,ids[::4],Z[i,::4])
    Z[:,i]=np.interp(ids,ids[::4],Z[::4,i])
Yd,Xd=np.gradient(Z,4)
slope=np.hypot(Xd,Yd)
value=np.clip(.84+.115*np.sin(Y*.19+np.cos(X*.11))+.038*noise-.22*slope,.31,1.)
data=np.stack((Z*100,-Xd,-Yd,value),axis=-1)
(d/'dem.json').write_text(json.dumps(np.round(data,4).tolist(),separators=(',',':')))
print(np.min(Z),np.max(Z),np.max(np.abs(Z[254:259,256:366])))
