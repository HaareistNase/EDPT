"""Coarse directional irradiance from deferred light increments, without scene pixels."""
import numpy as np
import struct

def probes(folder,depth,attrs,fov):
    import lamps
    points=np.pad(lamps.load(folder),((0,0),(0,4)))
    spots=lamps.spots(folder)
    cones=lamps.tiles(spots,fov,depth.shape[1]/depth.shape[0])
    lists=lamps.tiles(points,fov,depth.shape[1]/depth.shape[0])
    # Local least-squares fit of RGB irradiance over [1, nx, ny, nz].
    # Two depth layers prevent the station illuminating through the dash.
    count=32*18*2
    table=np.zeros((count,3,4),'<f4')
    path=folder/'energy0.diff'
    if not path.exists():
        print('Kein V14-Lichtpass in dieser Aufnahme')
        points[:,4:7]/=256*4*np.pi
        spots[:,4:7]/=256*4*np.pi
        return table.tobytes()*4+combined(points,spots,lists,cones)
    with path.open('rb') as f:w,h,fmt=struct.unpack('<III',f.read(12))
    if not (0<w<=4096 and 0<h<=4096 and fmt in (10,26) and path.stat().st_size==12+12*w*h):raise ValueError(path)
    energy=np.memmap(path,mode='r',dtype='<f4',offset=12,shape=(h,w,3))
    H,W=depth.shape
    y,x=np.mgrid[:H:max(1,H//720),:W:max(1,W//1280)]
    d=depth[y,x]
    a=np.frombuffer(attrs,dtype='<u4',count=H*W*4).reshape(H,W,4)[y,x]
    base=((a[:,:,1,None]>>np.array([0,8,16]))&255)/255.
    u=((a[:,:,0,None]>>np.array([10,20]))&1023)/1023.-.5
    rr=(u*u).sum(2)
    normals=np.dstack((np.ones_like(rr),u*np.sqrt(np.maximum(0,16-64*rr))[:,:,None],8*rr-1))
    e=energy[((y+.5)*h/H).astype(int),((x+.5)*w/W).astype(int)]
    valid=(d>=.025/100000)&(d<=1)&(base.max(2)>.045)&np.isfinite(e).all(2)
    ids=((d<.0025)*576+(y*18//H)*32+x*32//W)[valid]
    order=ids.argsort()
    dirs=normals[valid][order]
    def fit(values):
        irradiance=np.minimum(values[valid]/np.maximum(.08,base[valid]),6)[order]
        starts=np.r_[0,np.bincount(ids,minlength=count).cumsum()]
        for k in range(count):
            sl=slice(starts[k],starts[k+1])
            q=dirs[sl]
            if len(q)<8:continue
            reg=np.diag([.01,.08,.08,.08])*len(q)
            table[k]=np.linalg.solve(q.T@q+reg,q.T@irradiance[sl]).T
        # Scale only the linear irradiance, after fitting and lamp subtraction.
        return (table * 0.5).tobytes()
    original=fit(e)
    ep=lamps.estimate(points,lists,fov,d,normals,e,base) if len(points) else e
    es=lamps.estimate(spots,cones,fov,d,normals,ep,base) if len(spots) else ep
    return original+fit(ep)+fit(np.maximum(0,e-(ep-es)))+fit(es)+combined(points,spots,lists,cones)

def combined(points,spots,lists,cones):
    import lamps
    return lamps.pack(np.vstack([points,spots]),[np.r_[a,b+len(points)] for a,b in zip(lists,cones)])
