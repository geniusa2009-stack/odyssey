"""Trim the CC0 wind recording, crossfade the loop. Use UE's local Vorbis decoder on Mac."""
import sys, ctypes as c, wave, numpy as np
from pathlib import Path
engine,cache=map(Path,sys.argv[1:3])
c.CDLL(str(engine/'Binaries/ThirdParty/Ogg/Mac/libogg.dylib'),mode=c.RTLD_GLOBAL)
lib=c.CDLL(str(engine/'Binaries/ThirdParty/Vorbis/Mac/libvorbis.dylib'))
f=c.create_string_buffer(65536)
assert lib.ov_fopen(str(cache/'wind.ogg').encode(),f)==0
data=bytearray()
buf=c.create_string_buffer(8192)
s=c.c_int(0)
while True:
 n=lib.ov_read(f,buf,len(buf),0,2,1,c.byref(s))
 if not n:break
 if n>0:data.extend(buf.raw[:n])
lib.ov_clear(f)
samples=np.frombuffer(data,dtype='<i2').astype(float)
rate=16000
assert len(samples)>rate*40
# Use an even passage with a slow rise and fall. Fold the final 2 s onto the head.
a=samples[rate*10:rate*36]
a-=np.mean(a)
r=np.linspace(0,1,rate*2)
a[:len(r)]=r*a[:len(r)]+(1-r)*a[-len(r):]
a=a[:-len(r)]
with wave.open(str(cache/'Wind.wav'),'wb') as w:
 w.setparams((1,2,rate,0,'NONE',''))
 w.writeframes((a*24300/np.max(np.abs(a))).astype('<i2').tobytes())
print('seconds',len(samples)/rate,'rms',np.std(a))
