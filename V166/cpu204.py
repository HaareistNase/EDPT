from pathlib import Path
import struct,numpy as np,os,time
from analyse178 import records
import lights166 as L
mem=bytearray(L.SIZE)
data=Path('verify/mask203.bin').read_bytes()
struct.pack_into('<I',mem,L.SURFACE-4,0x191)
mem[L.SURFACE:L.SURFACE+len(data)]=data
os.environ.update(EDPT_GPU199='1',EDPT_WORLD_PASSES='1')
_,_,cam,raw=next(records(Path('verify/lamps204.bin')))
def one(n):
 if n:os.environ['EDPT_ASYNC204']='1'
 else:os.environ.pop('EDPT_ASYNC204',None)
 L._cache198.clear()
 t=time.perf_counter()
 msg=L.prepare(mem,cam.tobytes(),raw,L.Exposure173(),256)
 dt=1000*(time.perf_counter()-t)
 size=struct.unpack_from('<I',mem,L.OUTPUT)[0]
 return dt,mem[L.OUTPUT:L.OUTPUT+4+size]
times=[[],[]]
for j in range(32):
 a,b=one(j%2),one(1-j%2)
 assert a[1]==b[1]
 times[j%2].append(a[0])
 times[1-j%2].append(b[0])
print('32 identical cold-cache pairs, median ms serial / parallel',np.median(times,axis=1))
