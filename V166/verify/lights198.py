"""Run from the source directory after check.cmd. Uses the local volume fixture."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import lights166 as L,struct,time,statistics as st

from pathlib import Path
mem=bytearray(L.SIZE)
data=Path('verify/compact191.bin').read_bytes()
struct.pack_into('<I',mem,L.SURFACE-4,0x191)
mem[L.SURFACE:L.SURFACE+len(data)]=data
raw=Path('verify/volumes.bin').read_bytes()
import numpy as np
cam=np.zeros(16,dtype='<f4');cam[4]=.7
lamps=[(0,0,cam,raw),(0,0,cam,raw*2)]
def run(cold):
 h=L.Exposure173();out=[];ms=[]
 for j in [0]*12+[1,0,1,1]:
  if cold:L._cache198.clear()
  _,_,cam,raw=lamps[j]
  t=time.perf_counter()
  if j:mem[L.SURFACE+4]^=1
  msg=L.prepare(mem,cam.tobytes(),raw,h,256)
  if j:mem[L.SURFACE+4]^=1
  if j and len(out)==12:assert not {'P','S'} & L._hits198
  ms.append((time.perf_counter()-t)*1000)
  n=struct.unpack_from('<I',mem,L.OUTPUT)[0]
  out.append(mem[L.OUTPUT:L.OUTPUT+4+n])
 print(cold,round(st.median(ms),3),L._hits198)
 return out
assert run(True)==run(False)
print('Light packets identical')
