"""View-space lighting from Elite's 32-byte point-volume instances."""
import csv
import numpy as np

def load(folder):
    batches=[]
    with (folder/'draws.csv').open() as f:
        for row in csv.DictReader(f):
            if int(row['ps']) not in (0x81812ef97fb4a361,0x70e6fca6cf692d2a) or row['stride1']!='32':continue
            prefix='light-'+str(int(row['seq']))+'-'
            vb=folder/(prefix+'instances.bin')
            cb=next(folder.glob(prefix+'vs-b2-*.bin'),None)
            if not vb.exists() or not cb or vb.stat().st_size!=32*int(row['instances']):continue
            b=np.fromfile(cb,'<f4',count=56,offset=int(cb.stem.split('-')[-2])*16)
            if len(b)!=56:continue
            b=b.reshape(-1,4)
            r=b[2:5,:3]
            if not np.allclose(r@r.T,np.eye(3),atol=.001) or not np.isclose(b[12,3],.025):continue
            v=np.fromfile(vb,'<f4').reshape(-1,8)
            rgb=((v[:,4,None].view('<u4')>>np.array([0,10,20]))&1023)/1023.
            xyz=(v[:,:3]-b[6:9,3])@r.T
            lights=np.column_stack((xyz,v[:,3],rgb*v[:,5,None],v[:,6])).astype('<f4')
            keep=np.isfinite(lights).all(1)&(v[:,3]>0)&(v[:,3]<1e5)&(v[:,5]>0)&(v[:,5]<1e10)&(rgb.max(1)>0)&(xyz[:,2]+v[:,3]>0)
            batches.append(lights[keep])
    return np.vstack(batches) if batches else np.empty((0,8),'<f4')

def tiles(lights,fov,aspect):
    # Four side planes per tile. The radius is tested against normalized planes.
    t=np.tan(np.radians(fov/2))
    x,y,z,r=lights[:,:4].T
    def sides(a,edges):
        d=(a[None,:]-edges[:,None]*z)/np.sqrt(1+edges[:,None]**2)
        return (d[:-1]>=-r)&(d[1:]<=r)
    horiz=sides(x,np.linspace(-t*aspect,t*aspect,33))
    vert=sides(-y,np.linspace(-t,t,19))
    return [np.flatnonzero(row&col) for row in vert for col in horiz]

def pack(lights,lists):
    header=np.zeros((576,2),'<u4')
    ids=np.concatenate(lists).astype('<u4')
    header[:,1]=[len(v) for v in lists]
    header[:,0]=header[:,1].cumsum()-header[:,1]
    print('Punktlichter / Spots',sum(lights[:,11]==0),sum(lights[:,11]>0),'pro Kachel',round(len(ids)/576,1),'max',header[:,1].max())
    return header.tobytes()+ids.tobytes()+lights.astype('<f4').tobytes()

def estimate(lights,lists,fov,depth,normal,e,base):
    # Fit one exposure scale against the observed light increment, then remove
    # the estimated diffuse component from the low-frequency probe fit.
    H,W=depth.shape
    scale=2*np.tan(np.radians(fov/2))/H
    z=.025/np.maximum(depth,2.5e-7)
    y,x=np.indices((H,W))
    p=np.stack(((x+.5-W/2)*scale*z,(H/2-y-.5)*scale*z,z),2).astype('f')
    n=normal[:,:,1:].astype('f')
    n[(p*n).sum(2)>0]*=-1
    predicted=np.zeros_like(e)
    for k,ids in enumerate(lists):
        if not len(ids):continue
        row,col=divmod(k,32)
        s=np.s_[row*H//18:(row+1)*H//18,col*W//32:(col+1)*W//32]
        lo=p[s].min((0,1))
        hi=p[s].max((0,1))
        bound=np.maximum(0,np.maximum(lo-lights[ids,:3],lights[ids,:3]-hi))
        for j in ids[(bound**2).sum(1)<lights[ids,3]**2]:
            src=lights[j]
            delta=src[:3]-p[s]
            dist2=np.einsum('ijk,ijk->ij',delta,delta)
            inside=dist2<src[3]**2
            if not inside.any():continue
            q=np.maximum(.0001,dist2[inside])
            cosine=np.maximum(0,(delta[inside]*n[s][inside]).sum(1)/np.sqrt(q))
            weight=cosine*(1-(q/src[3]**2)**2)**2/np.maximum(q,max(.0001,src[7]**2))
            if src[11]>0:
                alignment=-(delta[inside]*src[8:11]).sum(1)/np.sqrt(q)
                blend=np.clip((alignment-src[11])/(1-src[11]),0,1)
                weight*=blend*blend*(3-2*blend)
            predicted[s][inside]+=weight[:,None]*src[4:7]
    pred=(predicted*base).mean(2)
    obs=e.mean(2)
    ok=(pred>1)&(obs>.0001)&(obs<5)&(depth>0)
    factor=np.clip(np.percentile(obs[ok]/pred[ok],35),1e-6,.02) if ok.sum()>100 else 1/(256*4*np.pi)
    print('Lichtskalierung',factor,'Messwerte',ok.sum())
    lights[:,4:7]*=factor
    return np.maximum(0,e-predicted*factor*base)
def direction(bits):
    # The low three bits select the signed dominant axis. Two signed ratios
    # encode the remaining components in cyclic order.
    k=bits.view('<i4')
    axis=k&3
    if np.any(axis==3):raise ValueError('Spot axis')
    eye=np.eye(3)
    v=eye[axis]*np.where(k[:,None]&4,-1,1)
    v+=eye[(axis+2)%3]*(((k<<15)>>18)/8192)[:,None]
    v+=eye[(axis+1)%3]*((k>>17)/16384)[:,None]
    return v/np.linalg.norm(v,axis=1)[:,None]

def spots(folder):
    strides={0xc6e6e419da9f6fad:12,0x50364c9d994141d5:28,0x3d8442d2fc1dcadd:12}
    batches=[]
    with (folder/'draws.csv').open() as f:
        for row in csv.DictReader(f):
            stride=strides.get(int(row['ps']))
            if not stride:continue
            prefix='light-'+str(int(row['seq']))+'-vs-'
            vb=next(folder.glob(prefix+'t0-*.bin'),None)
            cb=next(folder.glob(prefix+'b2-*.bin'),None)
            if not vb or not cb:continue
            b=np.fromfile(cb,'<f4',count=56,offset=int(cb.stem.split('-')[-2])*16)
            if len(b)!=56:continue
            b=b.reshape(-1,4)
            r=b[2:5,:3]
            if not np.allclose(r@r.T,np.eye(3),atol=.001) or not np.isclose(b[12,3],.025):continue
            start=int(vb.stem.split('-')[-2])+int(row['first'])
            size=int(row['instances'])*stride
            if (start*stride+size)*4>vb.stat().st_size:continue
            v=np.fromfile(vb,'<f4',count=size,offset=start*stride*4).reshape(-1,stride)
            xyz=(v[:,:3]-b[6:9,3])@r.T
            axis=direction(v[:,7])@r.T
            if stride==28:
                err=np.linalg.norm(axis-v[:,20:23],axis=1)
                print('Projektionsabgleich',len(err),'max',err.max())
                if not np.all(err<.002):continue
            rgb=((v[:,6,None].view('<u4')>>np.array([0,10,20]))&1023)/1023.
            cs=v[:,8].copy().view('<f2').reshape(-1,2).astype('f')
            lights=np.column_stack((xyz,v[:,3],rgb*v[:,5,None],np.full(len(v),.04),axis,cs[:,0])).astype('<f4')
            keep=np.isfinite(lights).all(1)&(v[:,3]>0)&(v[:,3]<1e5)&(v[:,5]>0)&(v[:,5]<1e10)&(rgb.max(1)>0)&(xyz[:,2]+v[:,3]>0)
            keep&=(cs[:,0]>0)&(cs[:,0]<1)&(abs((cs*cs).sum(1)-1)<.002)
            batches.append(lights[keep])
    return np.vstack(batches) if batches else np.empty((0,12),'<f4')
