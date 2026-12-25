"""V147 light extraction, fitting and tile lists for a single live frame."""
import numpy as np
from concurrent.futures import ThreadPoolExecutor,wait
_pool169=ThreadPoolExecutor(5)
import struct
import ctypes
import os
from pathlib import Path
_predict=None
_native_path=Path(__file__).resolve().with_name("predict166.dll")
if _native_path.exists() and not os.getenv("EDPT_REFERENCE_LIGHTS"):
    _native=ctypes.CDLL(str(_native_path))
    _emitting=_native.emitting166
    _emitting.argtypes=[ctypes.c_void_p,ctypes.c_void_p]
    _emitting.restype=ctypes.c_int
    _predict=_native.predict182
    _predict.argtypes=[ctypes.c_void_p]*7
    _predict.restype=None
    _native.merge175.restype=_native.subtract175.restype=None
    _native.samples191.restype=None
    _native.samples173.restype=_native.systems173.restype=_native.hud173.restype=None

SURFACE=796+64
INPUT=SURFACE+3840*2160*28+8
OUTPUT=INPUT+2097152
HUD=OUTPUT+8388608+4
SIZE=HUD+259201*4+4

def pointers175(*arrays):
    return [ctypes.c_void_p(a.ctypes.data) for a in arrays]

def tiles(lights,fov,aspect,compact=False):
    # Four side planes per tile. The radius is tested against normalized planes.
    t=np.tan(np.radians(fov/2))
    x,y,z,r=lights[:,:4].T
    def sides(a,edges):
        d=(a[None,:]-edges[:,None]*z)/np.sqrt(1+edges[:,None]**2)
        return (d[:-1]>=-r)&(d[1:]<=r)
    horiz=sides(x,np.linspace(-t*aspect,t*aspect,33))
    vert=sides(-y,np.linspace(-t,t,19))
    if compact:
        offsets=np.empty(577,'i4')
        ids=np.empty(576*len(lights),'i4')
        h,v=map(np.ascontiguousarray,(horiz,vert))
        used=_native.tiles175(len(lights),*pointers175(h,v,offsets,ids))
        return offsets,ids[:used]
    return [np.flatnonzero(row&col) for row in vert for col in horiz]

def pack175(points,spots,lists,cones):
    header=np.empty((576,2),'i4')
    ids=np.empty(len(lists[1])+len(cones[1]),'i4')
    _native.merge175(len(points),*pointers175(*lists,*cones,header,ids))
    return header.tobytes()+ids.tobytes()+points.tobytes()+spots.tobytes()

def slices180(packed):
    # Header offset in bytes relative to the emitter table. Zero means full list.
    header=np.frombuffer(packed,'i4',1152)
    count=int(header[-2])+int(header[-1])
    ids=np.frombuffer(packed,'i4',count,4608)
    lamps=np.frombuffer(packed,'f4',offset=4608+4*count)
    compact=np.empty(9*1152,"i4")
    capacity=min(count*9,(8388608-56608-len(packed)-compact.nbytes)//4)
    if capacity<=0:return
    output=np.empty(capacity,"i4")
    n=_native.slices180(*pointers175(header,ids,lamps,compact,output),ctypes.c_int(capacity))
    if n>=0:
        return compact.tobytes()+output[:n].tobytes()

def pack(lights,lists):
    header=np.zeros((576,2),'<u4')
    ids=np.concatenate(lists).astype('<u4')
    header[:,1]=[len(v) for v in lists]
    header[:,0]=header[:,1].cumsum()-header[:,1]
    return header.tobytes()+ids.tobytes()+lights.astype('<f4').tobytes()

def geometry170(fov,depth,normal):
    # Fit one exposure scale against the observed light increment, then remove
    # the estimated diffuse component from the low-frequency probe fit.
    H,W=depth.shape
    scale=2*np.tan(np.radians(fov/2))/H
    z=.025/np.maximum(depth,2.5e-7)
    y,x=np.indices((H,W))
    p=np.stack(((x+.5-W/2)*scale*z,(H/2-y-.5)*scale*z,z),2).astype('f')
    n=normal[:,:,1:].astype('f')
    dot=p*n
    n[(dot[:,:,0]+dot[:,:,1]+dot[:,:,2])>0]*=-1
    return p,np.ascontiguousarray(n)

def predict170(lights,lists,geometry,e,score=None):
    p,n=geometry
    H,W=p.shape[:2]
    predicted=np.zeros_like(e)
    if _predict is not None and (H,W)==(180,320) and predicted.dtype==np.float64:
        if isinstance(lists,tuple):
            offsets,ids=lists
        else:
            ids=np.concatenate(lists).astype(np.int32)
            offsets=np.empty(577,np.int32)
            offsets[0]=0
            np.cumsum([len(x) for x in lists],out=offsets[1:])
        arrays=(np.ascontiguousarray(p),np.ascontiguousarray(n),
                np.ascontiguousarray(lights,dtype=np.float32),ids,offsets,predicted)
        weights=np.zeros(len(ids)) if score is not None else None
        _predict(*(a.ctypes.data for a in arrays),None if weights is None else weights.ctypes.data)
        if score is not None:score[:]=np.bincount(ids,weights,minlength=len(lights))
    else:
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
                if score is not None:score[j]+=weight.sum()
                predicted[s][inside]+=weight[:,None]*src[4:7]
    return predicted

def mean170(rgb):
    return (rgb[:,:,0]+rgb[:,:,1]+rgb[:,:,2])/3

# Diagnostics never adjust lamp values. One record per shared request.
_gain178={}
_record178=0
def subtract170(lights,predicted,depth,e,base,history,kind):
    if history is not None and _predict is not None:
        ratios=np.empty(57600)
        n=_native.ratios175(*pointers175(predicted,base,e,depth,ratios))
        factor=np.clip(np.percentile(ratios[:n],35),1e-6,.02) if n>100 else 1/(256*4*np.pi)
        factor=history.update(kind,factor,n)
        _gain178[kind]=float(factor)
        lights[:,4:7]*=factor
        _native.subtract175(*pointers175(predicted,base,e),ctypes.c_double(factor))
        return e
    pred=mean170(predicted*base)
    obs=mean170(e)
    ok=(pred>1)&(obs>.0001)&(obs<5)&(depth>0)
    factor=np.clip(np.percentile(obs[ok]/pred[ok],35),1e-6,.02) if ok.sum()>100 else 1/(256*4*np.pi)
    if history is not None:factor=history.update(kind,factor,int(ok.sum()))
    _gain178[kind]=float(factor)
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


def decode(raw,views=None):
    pos=0
    records=[]
    batches=[]
    while pos+232<=len(raw):
        size,count=struct.unpack_from('<II',raw,pos)
        if size not in (32,48,112) or count>16384 or pos+232+size*count>len(raw):break
        b=np.frombuffer(raw,'<f4',56,pos+8).reshape(14,4)
        v=np.frombuffer(raw,'<f4',count*size//4,pos+232).reshape(count,size//4)
        pos+=232+size*count
        # VS b2 row 1 is the render extent, not the RR input size.
        # Auxiliary views share the same light shaders and near plane.
        # Reject them before any coordinate conversion, fits or tile lists.
        main=b[1,0]==3840 and b[1,1]==2160
        if views is not None:views[0 if main else 1]+=1
        if not main:continue
        # Coalesce consecutive point draws only when all camera bytes match.
        # A malformed spot axis must still reject only its own batch.
        if size==32 and batches and batches[-1][0]==32 and b.tobytes()==batches[-1][1].tobytes():
            batches[-1][2].append(v)
        else:batches.append((size,b,[v]))
    for size,b,parts in batches:
        v=parts[0] if len(parts)==1 else np.concatenate(parts)
        count=len(v)
        r=b[2:5,:3]
        if not np.allclose(r@r.T,np.eye(3),atol=.001) or not np.isclose(b[12,3],.025):continue
        point=size==32
        xyz=(v[:,:3]-b[6:9,3])@r.T
        rgb=((v[:,4 if point else 6,None].view('<u4')>>np.array([0,10,20]))&1023)/1023.
        data=np.zeros((count,12),'<f4')
        data[:,:3]=xyz
        data[:,3]=v[:,3]
        data[:,4:7]=rgb*v[:,5,None]
        data[:,7]=v[:,6] if point else .04
        keep=(v[:,3]>0)&(v[:,3]<1e5)&(v[:,5]>0)&(v[:,5]<1e10)&(rgb.max(1)>0)&(xyz[:,2]+v[:,3]>0)
        if not point:
            try:axis=direction(v[:,7])@r.T
            except ValueError:continue
            if size==112:keep &= np.linalg.norm(axis-v[:,20:23],axis=1)<.002
            cs=v[:,8].copy().view('<f2').reshape(-1,2).astype('f')
            keep &= (cs[:,0]>0)&(cs[:,0]<1)&(abs((cs*cs).sum(1)-1)<.002)
            data[:,8:11]=axis
            data[:,11]=cs[:,0]
        records.append(data[keep&np.isfinite(data).all(1)])
    return np.vstack(records) if records else np.empty((0,12),'<f4')

class Compact191:
    def __init__(self,mem):
        n=struct.unpack_from('<I',mem,SURFACE)[0]
        self.mask203=None
        if n&0x80000000:
            if (n&0x7fffffff)>3840*2160:raise ValueError('V203 emitter count')
            self.mask203=np.frombuffer(mem,'<u4',259200,SURFACE+1440004)
            n=0
        if n>262144:raise ValueError('V191 emitter count')
        self.words=np.frombuffer(mem,'<u4',360001+3*n,SURFACE)
        self.samples=self.words[1:230401].reshape(180,320,4)
        self.hud=self.words[230401:360001].view('f4').reshape(270,480)
        self.lights=self.words[360001:].reshape(n,3)

def sectors173(surface,fov):
    rows=np.empty((112*160,5))
    scale=2*np.tan(np.radians(fov/2))/2160
    compact=isinstance(surface,Compact191)
    fn=_native.sectors191 if compact else _native.sectors173
    n=fn(ctypes.c_void_p((surface.words if compact else surface).ctypes.data),ctypes.c_double(scale),ctypes.c_void_p(rows.ctypes.data))
    if n<0:return emitters(surface,fov)
    z=rows[:n,1].astype('f')
    power=rows[:n,2:]
    rank=np.argsort(-power.mean(1)/z**2)
    near=z[rank]<10
    ids=np.r_[rank[near][:16],rank[~near][:32]]
    table=np.zeros((49,4),'<f4')
    table[0,0]=len(ids)
    table[1:1+len(ids),0]=rows[ids,0]
    table[1:1+len(ids),1:]=power[ids]
    return table.tobytes()

def emitters(surface,fov):
    # V147 image sectors and logarithmic depth bands, projected pixel area.
    table=np.zeros((49,4),'<f4')
    if isinstance(surface,Compact191):
        if not len(surface.lights):return table.tobytes()
        records=surface.lights[np.argsort(surface.lights[:,0],kind='stable')]
        idx=records[:,0].astype(np.intp)
        depth=records[:,1].view('f4')
        code=records[:,2]
    else:
        if _predict is not None and surface.flags.c_contiguous and surface.shape==(2160,3840,6) and surface.dtype==np.uint32:
            indices=np.empty(3840*2160,np.int32)
            idx=indices[:_emitting(surface.ctypes.data,indices.ctypes.data)].astype(np.intp)
        else:
            idx=np.flatnonzero(surface[:,:,4].ravel())
        if not len(idx):return table.tobytes()
        code=surface.reshape(-1,6)[idx,4]
        depth=surface.reshape(-1,6)[idx,0].view('f4')
    e=((code[:,None]>>np.array([0,9,18]))&511)*np.exp2((code>>27).astype('f')-24)[:,None]
    z=.025/np.maximum(depth,1e-8)
    keep=(e.max(1)>.05)&(depth<=1)&(z<50000)
    idx,z,e=idx[keep],z[keep],e[keep]
    if not len(idx):return table.tobytes()
    y,x=divmod(idx,3840)
    scale=2*np.tan(np.radians(fov/2))/2160
    key=(np.floor(np.log2(z)*5).astype('i8')*64+x*16//3840)*64+y*10//2160
    _,labels=np.unique(key,return_inverse=True)
    wt=e.mean(1)
    total=np.bincount(labels,weights=wt)
    dx=x-(np.bincount(labels,weights=x*wt)/total)[labels]
    dy=y-(np.bincount(labels,weights=y*wt)/total)[labels]
    order=np.lexsort((dx*dx+dy*dy,labels))
    rep=order[np.r_[True,np.diff(labels[order])!=0]]
    power=np.array([np.bincount(labels,weights=c*(scale*z)**2) for c in e.T]).T
    rank=np.argsort(-power.mean(1)/z[rep]**2)
    near=z[rep[rank]]<10
    ids=np.r_[rank[near][:16],rank[~near][:32]]
    table[0,0]=len(ids)
    table[1:1+len(ids),0]=idx[rep[ids]]
    table[1:1+len(ids),1:]=power[ids]
    return table.tobytes()

def unpack26(raw):
    def f(m,w):
        return (((m&((1<<(w+5))-1))<<(10-w)).astype('<u2')).view('<f2').astype('f')
    return np.nan_to_num(np.stack([f(raw,6),f(raw>>11,6),f(raw>>22,5)],-1),nan=0,posinf=0)

def instruments(hud,depth,fov):
    table=np.zeros((33,4),'<f4')
    if hud is None:return table.tobytes()
    color,mask=hud
    height,width=mask.shape
    scale=2*np.tan(np.radians(fov/2))/height
    groups=[]
    y,x=np.where(mask)
    energy=(color[y,x].astype('f')/255)**2.2
    bins=(y*5//height)*9+x*9//width
    for key in np.unique(bins):
        idx=bins==key
        weights=energy[idx].sum(1)
        if weights.sum()<=0:continue
        cx,cy=np.average(x[idx],weights=weights),np.average(y[idx],weights=weights)
        zbuf=depth[y[idx],x[idx]]
        valid=zbuf[np.isfinite(zbuf)&(zbuf>.0025)]
        z=min(1.,.8*.025/np.median(valid)) if valid.size else 1.
        area=(scale*z)**2
        flux=energy[idx].sum(0)*area*12
        groups.append((flux.sum(),[(cx+.5-width/2)*scale*z,(height/2-cy-.5)*scale*z,z,max(.0025,area*idx.sum()/np.pi)],flux))
    for j,(_,pos,power) in enumerate(sorted(groups,key=lambda g:-g[0])[:16]):
        table[0,0]+=1
        table[1+j*2]=pos
        table[2+j*2,:3]=power
    return table.tobytes()

_hud_y=((np.arange(270)+.5)*2160/270).astype(int)[:,None]
_hud_x=((np.arange(480)+.5)*3840/480).astype(int)
_lut173=np.nan_to_num((np.arange(2048,dtype='<u2')<<4).view('<f2').astype('f'),nan=0,posinf=0)
def spill(mem,surface,fov,native=False):
    if not struct.unpack_from('<I',mem,HUD)[0]:return bytes(528)
    from PIL import Image,ImageFilter
    raw=np.frombuffer(mem,'<u4',259200,HUD+4).reshape(2,270,480)
    if native:
        d=np.empty((270,480,3),'f')
        peak=np.empty((270,480),'f')
        _native.hud173(*(ctypes.c_void_p(v.ctypes.data) for v in (raw,_lut173,d,peak)))
    else:
        d=np.maximum(0,unpack26(raw[1])-unpack26(raw[0]))
        peak=d.max(2)
    level=Image.fromarray(np.uint8(255*np.minimum(peak*6,1)**.45))
    smooth=np.asarray(level.filter(ImageFilter.BoxBlur(2)),dtype='f')
    mask=((np.asarray(level,dtype='f')>smooth+9)&(peak>.004))|(peak>.075)
    color=np.zeros(d.shape,'u1')
    color[mask]=np.rint(255*np.clip(d[mask]*9,0,1)**(1/2.2)).astype('u1')
    depth=surface.hud if isinstance(surface,Compact191) else surface[_hud_y,_hud_x,0].view('f4')
    return instruments((color,mask),depth,fov)

class Exposure173:
    def __init__(self):
        self.last={}
        self.trace={}
        self.spotWindow=[]
        self.specDelta=0.

    def update(self,kind,value,n):
        previous=self.last.get(kind)
        result=value
        if previous is not None:
            # Only damp the shared calibration, never the individual lamp intensities.
            if n<=100:result=previous
            else:
                target=min(previous*1.6,max(previous*.625,value))
                result=previous+.35*(target-previous)
        if n>100:self.last[kind]=result
        if kind=='S':
            self.specDelta=0.
            if n>100:
                self.spotWindow=(self.spotWindow+[float(result)])[-3:]
                if len(self.spotWindow)==3:
                    # Only if this frame leaves the range of the two prior
                    # estimates. Individual lamp power and diffuse stay live.
                    median=sorted(self.spotWindow)[1]
                    ratio=median/result
                    if abs(ratio-1)>.075:
                        self.specDelta=min(1.15,max(.85,ratio))-1.
            self.trace['spec']=round(1+self.specDelta,4)
        self.trace[kind]=f'{n}/{value:.3g}/{result:.3g}'
        return result

def samples173(surface,fov):
    rgb=(180,320,3)
    p,n=np.empty(rgb,'f'),np.empty(rgb,'f')
    dirs,base,e=(np.empty(rgb) for _ in range(3))
    d=np.empty(rgb[:2],'f')
    ptr=ctypes.c_void_p
    compact=isinstance(surface,Compact191)
    fn=_native.samples191 if compact else _native.samples173
    fn(ptr((surface.samples if compact else surface).ctypes.data),ctypes.c_double(2*np.tan(np.radians(fov/2))/180),
                       *(ptr(v.ctypes.data) for v in (p,n,dirs,base,e,d)))
    return (p,n),dirs,base,e,d

def systems173(dirs,base,e,d,table):
    lhs=np.zeros((1152,4,4))
    rhs=np.zeros((1152,4,3))
    counts=np.zeros(1152,'i4')
    _native.systems173(*(ctypes.c_void_p(v.ctypes.data) for v in (dirs,base,e,d,lhs,rhs,counts)))
    valid=counts>=8
    if valid.any():table[valid]=np.linalg.solve(lhs[valid],rhs[valid]).transpose(0,2,1)
    return (table*.5).tobytes()

# One bounded entry per operation. Keys contain copies, never shared-memory views.
# Changing exposure/energy must still run subtraction and the residual fit each frame.
_cache198={}
_hits198=set()
def cached198(name,key,fn,*args):
    old=_cache198.get(name)
    if old is not None and old[0]==key:
        _hits198.add(name)
        return old[1]
    result=fn(*args)
    _cache198[name]=(key,result)
    return result

def decoded198(raw):
    views=[0,0]
    return decode(raw,views),views

def predict198(kind,lights,groups,geometry,e,score,fov,geoKey):
    if geoKey is None:return predict170(lights,groups,geometry,e,score)
    # The native predictor reads positions and normals, but no measured radiance.
    def run():
        return predict170(lights,groups,geometry,e,score),None if score is None else score.copy()
    predicted,saved=cached198(kind,(geoKey,fov,lights.tobytes(),score is None),run)
    if score is not None:score[:]=saved
    return predicted

def gpu199(surface):
    return isinstance(surface,Compact191) and os.getenv('EDPT_GPU199')=='1' and os.getenv('EDPT_WORLD_PASSES')=='1'

def prepare(mem,cam,fixture=None,history=None,budget=None):
    if not struct.unpack_from('<I',mem,SURFACE-4)[0]:return 'ohne Gitter'
    size=min(2097148,struct.unpack_from('<I',mem,INPUT)[0])
    raw=fixture if fixture is not None else mem[INPUT+4:INPUT+4+size]
    fov=np.degrees(2*np.arctan(np.linalg.norm(np.frombuffer(cam,'<f4')[4:7])))
    surface=Compact191(mem) if struct.unpack_from("<I",mem,SURFACE-4)[0]==0x191 else np.frombuffer(mem,'<u4',3840*2160*6,SURFACE).reshape(2160,3840,6)
    # Both jobs read the current shared frame. Join even on failure before release.
    jobs=[]
    early={}
    try:
        native=history is not None and _predict is not None
        if native and gpu199(surface):jobs.append(_pool169.submit(bytes,784))
        else:jobs.append(_pool169.submit(sectors173 if native else emitters,surface,fov))
        jobs.append(_pool169.submit(spill,mem,surface,fov,native))
        if native:jobs.append(_pool169.submit(samples173,surface,fov))
        _gain178.clear()
        _hits198.clear()
        data,views=cached198('D',bytes(raw),decoded198,raw)
        points=data[data[:,11]==0]
        spots=data[data[:,11]>0]
        # Each prediction depends on only its own tile list and the common
        # samples. Keep subtract170 in strict P,S order for exposure.
        def begin204(lamps,group,samples,k,key):
            geometry,dirs,base,e,d=samples.result()
            score=np.zeros(len(lamps))
            pred=predict198("PS"[k],lamps,group.result(),geometry,e,score,fov,key)
            return pred,score
        for name,lamps in [('T',points),('U',spots)]:
            # Snapshot before exposure fitting modifies RGB.
            jobs.append(_pool169.submit(cached198,name,(fov,native,lamps[:,:4].tobytes()),tiles,lamps,fov,320/180,native))
        if native and budget and len(points)+len(spots)>budget and os.getenv('EDPT_ASYNC204'):
            key=surface.samples[:,:,:2].tobytes() if isinstance(surface,Compact191) else None
            for k,lamps in enumerate((points,spots)):
                if len(lamps):early[k]=_pool169.submit(begin204,lamps,jobs[3+k],jobs[2],k,key)
        result=_assemble(mem,surface,points,spots,fov,jobs,history,budget,early)
        if os.getenv('EDPT_TRACE178'):
            trace178(mem,raw,cam,data)
        return result+' Cache198 '+(''.join(sorted(_hits198)) or '-')+f' Hauptansicht {views[0]} Nebenansicht verworfen {views[1]}'
    finally:
        if jobs:wait(jobs+list(early.values()))

def cone183(spots,fov):
    # Support of a spherical sector against each inward tile plane.
    # Edge tiles also receive projected secondary hits outside the view.
    t=np.tan(np.radians(fov/2))
    c=spots[:,11].astype(float)
    sine=np.sqrt(1-c*c)
    def planes(k,sign,edges):
        z=-edges[:,None]
        length=np.sqrt(1+z*z)
        d=(sign*spots[:,k]+z*spots[:,2])/length
        a=(sign*spots[:,8+k]+z*spots[:,10])/length
        def extent(v):
            return spots[:,3]*np.where(v>=c,1,np.maximum(0,v*c+sine*np.sqrt(np.maximum(0,1-v*v))))
        margin=.125+.005*spots[:,3]
        left=d[:-1]+extent(a[:-1])>=-margin
        right=-d[1:]+extent(-a[1:])>=-margin
        left[0]=right[-1]=True
        return left&right
    return planes(0,1,np.linspace(-t*16/9,t*16/9,33)),planes(1,-1,np.linspace(-t,t,19))

def restrict182(packed,active,planes=None,npoint=0):
    # Right-align live indices so original byte addresses (medium RNG seeds)
    # and accumulation order survive changes of the active set.
    h=np.frombuffer(packed,"i4",1152).reshape(-1,2)
    ids=np.frombuffer(packed,"i4",int(h[-1].sum()),4608)
    keep=active[ids]
    if planes is not None:
        pos=np.flatnonzero(keep & (ids>=npoint))
        tile=np.searchsorted(h[:,0],pos,side="right")-1
        spot=ids[pos]-npoint
        keep[pos]=planes[0][tile%32,spot]&planes[1][tile//32,spot]
    rank=np.empty(len(ids)+1,"i4")
    rank[0]=0
    np.cumsum(keep,out=rank[1:])
    pad=len(ids)-int(rank[-1])
    starts=rank[h[:,0]]
    out=np.column_stack((starts+pad,rank[h.sum(axis=1)]-starts))
    return out.tobytes()+bytes(4*pad)+ids[keep].tobytes()+packed[4608+4*len(ids):]

def _assemble(mem,surface,points,spots,fov,jobs,history,budget,early):
    native=history is not None and _predict is not None
    if native:
        geometry,dirs,base,e,d=jobs[2].result()
        table=np.zeros((1152,3,4),'<f4')
    else:
        if isinstance(surface,Compact191):
            a=np.zeros((180,320,6),dtype='<u4')
            a[:,:,[0,1,2,5]]=surface.samples
        else:a=surface[6::12,6::12].copy()
        d=a[:,:,0].view('f4')
        code=a[:,:,5]
        e=((code[:,:,None]>>np.array([0,9,18]))&511)*np.exp2((code>>27).astype('f')-24)[:,:,None]
        H,W=d.shape
        y,x=np.indices((H,W))
        count=1152
        table=np.zeros((count,3,4),'<f4')
        base=((a[:,:,2,None]>>np.array([0,8,16]))&255)/255.
        u=((a[:,:,1,None]>>np.array([10,20]))&1023)/1023.-.5
        rr=(u*u).sum(2)
        normals=np.dstack((np.ones_like(rr),u*np.sqrt(np.maximum(0,16-64*rr))[:,:,None],8*rr-1))

        valid=(d>=.025/100000)&(d<=1)&(base.max(2)>.045)&np.isfinite(e).all(2)
        ids=((d<.0025)*576+(y*18//H)*32+x*32//W)[valid]
        order=ids.argsort()
        dirs=normals[valid][order]
        def fit(values):
            irradiance=np.minimum(values[valid]/np.maximum(.08,base[valid]),6)[order]
            starts=np.r_[0,np.bincount(ids,minlength=count).cumsum()]
            keys=np.flatnonzero(np.diff(starts)>=8)
            lhs=np.empty((len(keys),4,4))
            rhs=np.empty((len(keys),4,3))
            diag=np.diag([.01,.08,.08,.08])
            for j,k in enumerate(keys):
                sl=slice(starts[k],starts[k+1])
                q=dirs[sl]
                lhs[j]=q.T@q+diag*len(q)
                rhs[j]=q.T@irradiance[sl]
            if len(keys):table[keys]=np.linalg.solve(lhs,rhs).transpose(0,2,1)
            # Scale only the linear irradiance, after fitting and lamp subtraction.
            return (table * 0.5).tobytes()

    # Predictions are independent. Exposure fitting must stay in source order.
    lists,cones=jobs[-2].result(),jobs[-1].result()
    limited=budget is not None and len(points)+len(spots)>budget
    if native and not limited:
        # Snapshot positions before exposure fitting modifies RGB. Build only
        # indices concurrently; attach the calibrated records after both fits.
        unscaled=pack175(points,spots,lists,cones)
        indexJob=None if gpu199(surface) and os.getenv("EDPT_SLICES204") else _pool169.submit(slices180,unscaled)
        if indexJob:jobs.append(indexJob)
    if not native:geometry=geometry170(fov,d,normals)
    pending=[]
    planes=None
    if limited and len(spots) and not os.getenv("EDPT_REF183"):
        planes=_pool169.submit(cached198,"C",(fov,spots[:,:4].tobytes(),spots[:,8:].tobytes()),cone183,spots,fov)
        jobs.append(planes)
    geoKey=None if early else surface.samples[:,:,:2].tobytes() if native and isinstance(surface,Compact191) else None
    scores=[]
    for lights,groups in [(points,lists),(spots,cones)]:
        if len(scores) in early:
            pred,score=early[len(scores)].result()
            scores.append(score)
            e=subtract170(lights,pred,d,e,base,history,"P" if lights is points else "S")
            continue
        score=np.zeros(len(lights)) if limited else None
        scores.append(score)
        if len(lights):
            job=_pool169.submit(predict198,"P" if lights is points else "S",lights,groups,geometry,e,score,fov,geoKey)
            jobs.append(job)
            pending.append((lights,job))
    for lights,job in pending:
        e=subtract170(lights,job.result(),d,e,base,history,"P" if lights is points else "S")
    npnt,nspt=len(points),len(spots)
    if limited:
        lamps=np.vstack((points,spots))
        power=lamps[:,4:7].max(axis=1).astype(float)
        dist2=np.sum(lamps[:,:3].astype(float)**2,axis=1)
        # Diffuse coverage plus a small fallback for fog-only sources.
        value=power*(np.concatenate(scores)+.01/(1+dist2))
        # Reserve up to 32 slots for distant shafts without a lit receiver.
        shaft=power*lamps[:,3]**2/(1+dist2)*lamps[:,11]**4
        candidates=np.flatnonzero((lamps[:,11]>.65)&(lamps[:,2]>20))
        reserve=candidates[np.argsort(-shaft[candidates],kind="stable")[:min(32,budget//4)]]
        priority=np.zeros(len(lamps),bool)
        priority[reserve]=True
        lampOrder=np.lexsort((-value,~priority,dist2>100))
        active=np.zeros(len(lamps),bool)
        active[lampOrder[:budget]]=True
        npnt=int(active[:len(points)].sum())
        nspt=budget-npnt
        if native:
            packed=restrict182(pack175(points,spots,lists,cones),active,planes.result() if planes else None,len(points))
            indexJob=None if gpu199(surface) and os.getenv("EDPT_SLICES204") else _pool169.submit(slices180,packed)
            if indexJob:jobs.append(indexJob)
    gpuFit=native and gpu199(surface)
    fitted=bytes(55296) if gpuFit else systems173(dirs,base,e,d,table) if native else fit(e)
    hud=jobs[1].result()
    groups=int(struct.unpack_from("<f",hud)[0])
    sources=bytearray(jobs[0].result())
    medium=int(np.mean((d>.025/1800)&(d<.025/20))>.05)
    struct.pack_into('<I',sources,4,medium)
    beams=int(np.count_nonzero((spots[:,11]>.65)&(spots[:,2]>20)&(active[len(points):] if limited else True)))
    if native and not limited:
        prefix=len(unscaled)-points.nbytes-spots.nbytes
        packed=unscaled[:prefix]+points.tobytes()+spots.tobytes()
    elif not native:packed=pack(np.vstack([points,spots]),[np.concatenate((a,b+len(points))) for a,b in zip(lists,cones)])
    if limited and not native:packed=restrict182(packed,active,planes.result() if planes else None,len(points))
    packet=sources+hud+fitted+packed
    if native:
        extra=indexJob.result() if indexJob else None
        if extra:
            struct.pack_into('<I',packet,8,len(packet))
            packet.extend(extra)
        if len(spots):struct.pack_into('<f',packet,12,history.specDelta)
    if gpuFit:
        # Keep lamp list offsets unchanged. The worker validates the trailer.
        struct.pack_into('<I',packet,0,0xF1990001)
        packet.extend(e.astype('<f4').tobytes())
        packet.extend(surface.mask203.tobytes() if surface.mask203 is not None else surface.lights[:,0].tobytes())
        packet.extend(struct.pack('<If',0x80000000|259200 if surface.mask203 is not None else len(surface.lights),2*np.tan(np.radians(fov/2))/2160))
    if len(packet)>8388608:raise ValueError('Lamp packet overflow')
    struct.pack_into('<I',mem,OUTPUT,len(packet))
    mem[OUTPUT+4:OUTPUT+4+len(packet)]=packet
    refs=int(np.frombuffer(packed,'i4',1152)[1::2].sum())
    return f'Punkte {npnt} Spots {nspt} RohPS {len(points)}+{len(spots)} KachelIDs {refs} Medium {medium} Fernspots {beams} HUD-Lichter {groups} Proben {np.count_nonzero(table[:,0,0]) if not gpuFit else -1} GPU-Licht {int(gpuFit)}'


def trace178(mem,raw,cam,data):
    global _record178
    run=os.environ['EDPT_TRACE178']
    req=struct.unpack_from('<Q',mem)[0]
    batches=[];pos=0
    while pos+232<=len(raw):
        stride,n=struct.unpack_from('<II',raw,pos)
        if stride not in (32,48,112) or n>16384 or pos+232+n*stride>len(raw):break
        batches.append((stride,n))
        pos+=232+n*stride
    counts=[sum(n for stride,n in batches if stride==s) for s in (32,48,112)]
    near=np.linalg.norm(data[:,:3],axis=1)<data[:,3]+10
    spots=data[:,11]>0
    row=[run,req,len(batches),*counts,len(data)-spots.sum(),spots.sum(),(near&~spots).sum(),(near&spots).sum(),_gain178.get('P',0),_gain178.get('S',0)]
    with open('Licht178.csv','a') as f:print(*row,sep=',',file=f)
    # Bounded replay of lamp batches and projection, no frame or player data.
    if _record178<96:
        with open(os.getenv('EDPT_CAPTURE178','Licht178.bin'),'wb' if not _record178 else 'ab') as f:
            f.write(struct.pack('<QQI',int(run),req,pos));f.write(cam[:64]);f.write(raw[:pos])
        _record178+=1
