import numpy as np
from pathlib import Path
import lights166 as L
data=Path("verify/compact191.bin").read_bytes()
full=np.memmap("verify/surface.bin",dtype="<u4",mode="r",shape=(1080,1920,6))
mem=bytes(L.SURFACE)+data
packet=L.Compact191(mem)
assert np.array_equal(packet.samples,full[3::6,3::6][:,:,[0,1,2,5]])
assert np.array_equal(packet.hud.view("u4"),full[2::4,2::4,0])
ids=packet.lights[:,0]
assert len(np.unique(ids))==len(ids)
assert np.array_equal(packet.lights[:,1:],full.reshape(-1,6)[ids][:,[0,4]])
for f in [L.emitters,L.sectors173]:
 assert f(full,60)==f(packet,60),f
x=L.samples173(full,60);y=L.samples173(packet,60)
for u,v in zip((*x[0],*x[1:]),(*y[0],*y[1:])):assert np.array_equal(u,v)
print(len(data),"bytes",len(ids),"emitters, HUD, probes, sectors, calibration PASS")
import re
def hashes(p):
 return re.findall(r'FrameSHA (\w+)',Path(p).read_bytes().decode("utf-8","ignore").replace(chr(0),""))
ref=hashes("full195.txt")
for path in ["fhd.txt","full195.txt"]:
 b=hashes(path)
 print(path,len(b),sum(i==j for i,j in zip(ref,b)))
 assert len(b)==16 and b==ref
