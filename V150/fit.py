import numpy as np
from PIL import Image
from pathlib import Path
import struct,json,os,hashlib
folder=Path(os.environ.get('EDPT91_REFS',str(Path.home()/'Pictures'/'Frontier Developments'/'Elite Dangerous')))
groups={'hangar':([165,167,169],[170,171,172,164]),'station':([163,166,168],[164,160,172])}
def path(i):return folder/f'Screenshot_{i:04d}.bmp'
def reference(i,size):
    with Image.open(path(i)) as im:
        assert im.size==(3840,2160)
        return np.asarray(im.convert('RGB').resize(size,Image.Resampling.LANCZOS),float)
def probe(g,pose,light,n):
    g.fixture=n
    try:
        g.render(pose,light,(1,1,2))
        return np.frombuffer(g.raw,'u1').reshape(g.size[1],g.size[0],4)
    finally:g.fixture=0

def install(buf,profile):
    for m in profile:
        struct.pack_into('<I2f4x18f',buf,16384+96*m['id'],2 if m['id'] in (6,7,8) else 1,m['indirect'],m['glow'],*np.ravel(m['lobes']))

def masks(ids):
    y,x=np.indices(ids.shape)
    scale=ids.shape[1]//768
    interior=ids>0
    for axis in (0,1):
        for d in (-scale,scale):interior&=np.roll(ids,d,axis)==ids
    held=(x//(24*scale)+3*(y//(24*scale)))%5==0
    return interior,held

def inverse(x):
    v=np.minimum(x/255,.98)**2
    return v/(1-v)

def calibrate(g,pose,light,buf,report,name):
    train,test=groups[name]
    raw=probe(g,pose,light,5)
    ids=raw[:,:,3]
    normal=raw[:,:,:3]/127.5-1
    diffuse=probe(g,pose,light,6)[:,:,:3]/255
    spec=probe(g,pose,light,7)[:,:,:3]/255
    target=np.median([reference(i,g.size) for i in train],axis=0)
    interior,held=masks(ids)
    valid=interior & ~held & (target.max(2)<237)
    # Reject orange/green UI and saturated reflections for the fill estimate.
    valid&=(target.max(2)-target.min(2)<25+.13*target.mean(2))
    basis=np.stack([np.maximum(normal[:,:,j]*sign,0)**2 for j in range(3) for sign in [1,-1]],2)
    profile=[]
    for entry in report:
        k=entry['mesh']
        count=int(np.sum(valid&(ids==k)))
        if k in (6,7,8) or count<70:continue
        profile.append(dict(id=k,geometry_id=entry['geometry_id'],samples=count,indirect=.14,glow=1.,lobes=np.zeros((6,3)).tolist()))
    install(buf,profile)
    g.vertices(buf,33)
    residual=inverse(probe(g,pose,light,0)[:,:,:3])
    for m in profile:
        select=valid&(ids==m['id'])
        A=basis[select]
        gain=np.maximum((diffuse+spec)[select],.015)
        Y=np.clip((inverse(target[select])-residual[select])/gain,0,3)
        # Robust nonnegative fit. Unsupported lobes shrink to the median.
        prior=np.tile(np.median(Y,0),(6,1))
        x=prior.copy()
        for _ in range(12):
            w=1/np.maximum(.015,np.mean(abs(A@x-Y),1))
            reg=15
            x=np.clip(np.linalg.solve(A.T@(w[:,None]*A)+np.eye(6)*reg,A.T@(w[:,None]*Y)+reg*prior),0,3)
        m['lobes']=x.tolist()
    # Sparse illuminated switches use one scalar, without altering intrinsic RGB.
    off=inverse(np.asarray(g.render(pose,light,(0,1,2))))
    for k in (6,7,8):
        mask=(ids==k)&~held
        cand=np.append(1.,np.geomspace(.5,4,40))
        errors=[]
        for a in cand:
            v=off[mask]+np.maximum(0,residual[mask]-off[mask])*a
            errors.append(np.mean(abs(255*np.sqrt(v/(1+v))-target[mask])))
        gain=float(cand[np.argmin(errors)])
        entry=next(r for r in report if r['mesh']==k)
        profile.append(dict(id=k,geometry_id=entry['geometry_id'],samples=int(mask.sum()),indirect=1.,glow=gain,lobes=np.zeros((6,3)).tolist()))
    print('fit',[(m['id'],m['samples']) for m in profile])
    Path(name+'-fill.json').write_text(json.dumps(dict(train=train,test=test,sha256={i:hashlib.sha256(path(i).read_bytes()).hexdigest() for i in train+test},materials=profile),indent=2))
    return profile

def validate(g,pose,light,old,new,name):
    test=groups[name][1]
    ids=probe(g,pose,light,5)[:,:,3]
    interior,held=masks(ids)
    result={}
    for i in test:
        ref=reference(i,g.size)
        err=np.stack([np.mean(abs(x-ref),2) for x in [old,new]],2)
        stats={}
        for label,mask in [('hits',ids>0),('spatial',interior&held)]+[(str(k),ids==k) for k in np.unique(ids) if k]:
            stats[label]=[int(mask.sum()),*np.round(err[mask].mean(0),3).tolist()]
        print(name,i,stats['hits'],stats['spatial'])
        if i==test[0]:
            assert stats['hits'][0]>0
        result[i]=stats
    Path(f'{name}-{g.size[0]}-metrics.json').write_text(json.dumps(result,indent=2))

