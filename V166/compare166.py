"""Compare complete live light packets with the Python reference on a recorded frame."""
import numpy as np
from pathlib import Path
import struct,time,statistics
import lights166 as l

def cone_test183():
    # Project actual points inside random spot cones. No occupied tile may
    # disappear, including points beyond the edges of the primary view.
    rng=np.random.default_rng(183)
    lamps=np.zeros((512,12),"f")
    lamps[:,:3]=rng.uniform(-30,30,(512,3))
    lamps[:,3]=rng.uniform(.5,100,512)
    axis=rng.normal(size=(512,3))
    axis/=np.linalg.norm(axis,axis=1)[:,None]
    lamps[:,8:11]=axis
    lamps[:,11]=rng.uniform(.15,.999,512)
    h,v=l.cone183(lamps,60)
    for _ in range(64):
        direction=rng.normal(size=axis.shape)
        direction/=np.linalg.norm(direction,axis=1)[:,None]
        p=lamps[:,:3]+direction*(lamps[:,3]*rng.random(512))[:,None]
        ok=np.flatnonzero(((axis*direction).sum(1)>=lamps[:,11])&(p[:,2]>.001))
        xy=p[ok,:2]/p[ok,2:3]*[9,-9]/np.tan(np.pi/6)+[16,9]
        x,y=np.clip(xy,0,[31,17]).astype(int).T
        assert np.all(h[x,ok]&v[y,ok])

def compare():
    cone_test183()
    native=l._predict
    assert native is not None
    mem=bytearray(l.SIZE)
    struct.pack_into('<I',mem,l.SURFACE-4,356)
    surface=Path('verify/surface.bin').read_bytes()
    assert len(surface)==2560*1440*28
    mem[l.SURFACE:l.SURFACE+len(surface)]=surface
    volumes=Path('verify/volumes.bin').read_bytes()
    # Replay an otherwise valid b2 and light batch with an auxiliary viewport.
    stride,num=struct.unpack_from('<II',volumes)
    aux=bytearray(volumes[:232+stride*num])
    assert len(l.decode(aux))>0
    struct.pack_into('<4f',aux,24,256,256,1/256,1/256)
    assert l.decode(aux).shape==(0,12)
    np.testing.assert_array_equal(l.decode(aux+volumes+aux),l.decode(volumes))
    # Synthetic HUD energy also exercises both native unsigned float formats.
    struct.pack_into('<I',mem,l.HUD,1)
    hud=np.frombuffer(mem,'<u4',259200,l.HUD+4).reshape(2,270,480)
    hud[1,30:180:10,100:220]=0x3c0780
    history=l.Exposure173()
    assert history.update('P',.004,101)==.004
    assert history.update('P',.00031,100)==.004
    assert .004<history.update('P',.02,101)<=.00485
    assert history.update('S',.003,250)==.003
    history.update('S',.003,250)
    high=history.update('S',.02,250)
    assert .85<=1+history.specDelta<1 and .003<=high*(1+history.specDelta)<high
    history.update('S',.003,10)
    assert history.specDelta==0
    for fov in (.595,.45,.75):
        cam=np.array([0]*4+[0,fov,0],'<f4')
        packets=[]
        for method in (None,native,native):
            l._predict=method
            times=[]
            for _ in range(5):
                start=time.perf_counter()
                note=l.prepare(mem,cam,volumes,l.Exposure173() if len(packets)==2 else None)
                times.append(1000*(time.perf_counter()-start))
            print(fov,note,round(statistics.median(times),2),'ms')
            length=struct.unpack_from('<I',mem,l.OUTPUT)[0]
            packets.append(mem[l.OUTPUT+4:l.OUTPUT+4+length])
        extra=struct.unpack_from('<I',packets[2],8)[0]
        if extra:
            assert extra==len(packets[0])
            header=np.frombuffer(packets[2],'<u4',1152,56608).reshape(576,2)
            ids=np.frombuffer(packets[2],'<u4',int(header[-1].sum()),61216)
            lamps=np.frombuffer(packets[2],'<f4',(extra-61216-ids.nbytes)//4,61216+ids.nbytes).reshape(-1,12)
            slices=np.frombuffer(packets[2],'<u4',9*1152,extra).reshape(9,576,2)
            kept=np.frombuffer(packets[2],'<u4',offset=extra+9*4608)
            edges=[-np.inf,2,5,10,20,40,80,160,320,np.inf]
            for z,layer in enumerate(slices):
                for (a,b),(c,d) in zip(header,layer):
                    row=ids[a:a+b]
                    hit=(lamps[row,2]-lamps[row,3]-.125<=edges[z+1])&(lamps[row,2]+lamps[row,3]+.125>=edges[z])
                    assert np.array_equal(row[hit],kept[c:c+d])
            print('IDs per depth slice',slices[:,:,1].sum(axis=1),'of',len(ids))
            packets[2]=packets[2][:extra]
            struct.pack_into('<I',packets[2],8,0)
        print('different bytes',sum(not a==b==c for a,b,c in zip(*packets)))
        assert packets[0]==packets[1]==packets[2]
        # Multipass fit must retain its pixel order under a lamp budget.
        note=l.prepare(mem,cam,volumes,None,budget=256)
        assert int(note.split()[1])+int(note.split()[3])==256
        # Force selection even on small captures. Verify both the volumetric
        # and depth-sliced lists, including their common lamp address base.
        l.prepare(mem,cam,volumes,l.Exposure173(),budget=8)
        size=struct.unpack_from("<I",mem,l.OUTPUT)[0]
        reduced=mem[l.OUTPUT+4:l.OUTPUT+4+size]
        off=struct.unpack_from("<I",reduced,8)[0]
        assert off==len(packets[2])
        hdr=np.frombuffer(reduced,"<u4",1152,56608).reshape(-1,2)
        assert hdr[-1].sum()==header[-1].sum()
        idx=np.frombuffer(reduced,"<u4",len(ids),61216)
        visible=set(idx[int(hdr[0,0]):])
        assert 0<len(visible)<=8
        assert set(np.frombuffer(reduced,"<u4",offset=off+9*4608))<=visible
        assert reduced[61216+ids.nbytes:off]==packets[2][61216+ids.nbytes:]

if __name__=='__main__':compare()
