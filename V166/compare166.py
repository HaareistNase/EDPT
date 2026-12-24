"""Compare complete live light packets with the Python reference on a recorded frame."""
import numpy as np
from pathlib import Path
import struct,time,statistics
import lights166 as l

def compare():
    native=l._predict
    assert native is not None
    mem=bytearray(l.SIZE)
    struct.pack_into('<I',mem,l.SURFACE-4,356)
    surface=Path('verify/surface.bin').read_bytes()
    assert len(surface)==2560*1440*28
    mem[l.SURFACE:l.SURFACE+len(surface)]=surface
    volumes=Path('verify/volumes.bin').read_bytes()
    for fov in (.595,.45,.75):
        cam=np.array([0]*4+[0,fov,0],'<f4')
        packets=[]
        for method in (None,native):
            l._predict=method
            times=[]
            for _ in range(5):
                start=time.perf_counter()
                note=l.prepare(mem,cam,volumes)
                times.append(1000*(time.perf_counter()-start))
            print(fov,note,round(statistics.median(times),2),'ms')
            length=struct.unpack_from('<I',mem,l.OUTPUT)[0]
            packets.append(mem[l.OUTPUT+4:l.OUTPUT+4+length])
        print('different bytes',sum(a!=b for a,b in zip(*packets)))
        assert packets[0]==packets[1]

if __name__=='__main__':compare()
