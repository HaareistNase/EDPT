import emissive
from sunlight import Light,FALLBACK
import hashlib,json,re,struct,time,sys,subprocess,contextlib
from pathlib import Path
import numpy as np
from PIL import Image,ImageWin
HOME=Path(__file__).resolve().parent
SHARED=HOME.parent.parent/'SHARED'
sys.path.insert(0,str(HOME.parent/'scene'))
import receiver as rx
from receiver import check
SCHEMA='edpt.scene.geometry.v1'
SPACE='raw Cobra model-local; no axis conversion'
FILE='EDPT.Geometry.V1.json'
LIMIT=64<<20

def fields(pairs):
    check(len(dict(pairs))==len(pairs),'duplicate JSON key')
    return dict(pairs)

def read_manifest(root):
    with (root/FILE).open('rb') as f:
        b=f.read((2<<20)+1)
    check(len(b)<=2<<20,'oversize')
    m=json.loads(b,object_pairs_hook=fields)
    check(m['schema']==SCHEMA and m['membership']=='session_accumulated' and m['coordinate_system']==SPACE,'layout')
    check(re.fullmatch('[0-9a-f]{32}',m['publisher']),'publisher')
    check(type(m['revision']) is int and m['revision']>0,'revision')
    return m

def entries(m):
    for key in ('session','frame','pid','support'):
        check(type(m[key]) is int and m[key]>0,key)
    check(type(m['meshes'])==list and len(m['meshes'])==m['support']<=1024 and m['failures']==[] and m['complete_candidate'] is True,'partial')
    rows={}
    for x in m['meshes']:
        rid=x['runtime_id'];key=x['id']
        check(type(rid)==int and rid>=0 and rid not in rows,'runtime_id')
        check(re.fullmatch('[0-9a-f]{64}',key) and x['file']==key+'.mesh','SHA path')
        check(set(x)=={'runtime_id','id','file','vertices','triangles'},'unexpected layout')
        nv,nt=x['vertices'],x['triangles']
        check(type(nv)==type(nt)==int and 3<=nv<=65536 and 1<=nt<=1000000,'counts')
        rows[rid]=(key,nv,nt)
    return tuple(sorted(rows.items()))

class Feed:
    def __init__(self,root):
        self.root=root
        self.pub=None
        self.rev=0
        self.changed=0
        self.verified={}
        self.valid=None
        self.reason='waiting'
        self.scope=None
        self.group=None
        self.reads=0
        self.pending={}
    def load(self,rows):
        cache=self.root/'GeometryCache'
        check(cache.resolve(strict=True)==cache.absolute(),'cache redirect')
        total=0
        for key,nv,nt in set(v for rid,v in rows):
            path=cache/(key+'.mesh')
            check(path.resolve(strict=True)==path.absolute(),'mesh redirect')
            st=path.stat()
            expected=8+12*(nv+nt)
            total+=expected
            check(total<=LIMIT and st.st_size==expected,'length/budget')
            token=(st.st_ino,st.st_mtime_ns,st.st_size,nv,nt)
            if self.verified.get(key)==token:continue
            with path.open('rb') as f:b=f.read(expected+1)
            self.reads+=1
            check(len(b)==expected and hashlib.sha256(b).hexdigest()==key,'digest')
            check(struct.unpack_from('<II',b)==(nv,nt*3),'header')
            check(np.isfinite(np.frombuffer(b,'<f4',nv*3,8)).all(),'vertices')
            check(np.frombuffer(b,'<u4',nt*3,8+12*nv).max()<nv,'index')
            self.pending[key]=b
            self.verified[key]=token
    def poll(self,now=None):
        now=time.monotonic() if now is None else now
        self.valid=None
        try:
            m=read_manifest(self.root)
            pub,rev=m['publisher'],m['revision']
            if self.pub!=pub:
                self.previous=m
                self.pub,self.rev,self.changed=pub,rev,None
                raise ValueError('wait revision progress')
            check(rev>=self.rev,'revision regression')
            if rev>self.rev:self.rev,self.changed,self.previous=rev,now,m
            else:check(m==self.previous,'manifest changed without revision')
            check(m['active'] is True,'inactive')
            check(self.changed is not None and now-self.changed<2,'stale revision')
            rows=entries(m)
            scope=(m['pid'],m['session'])
            if scope!=self.scope:
                self.scope,self.group=scope,None
            check(self.group is None or self.group==rows,'group changed: restart session')
            keys={r[0] for _,r in rows}
            for k in list(self.pending):
                if k not in keys:
                    self.pending.pop(k)
                    self.verified.pop(k,None)
            self.load(rows)
            self.valid=(m,rows)
            self.reason='ready'
        except (ValueError,OSError,KeyError,TypeError,OverflowError,RecursionError,RuntimeError) as e:
            self.reason='geometry '+str(e)[:120]
        return self.reason
    def join(self,source,frame,support):
        check(self.valid is not None,self.reason)
        m,rows=self.valid
        check(self.scope==source[:2],'PID/session mismatch')
        check(frame>=m['frame'],'waiting for matching or later Scene frame')
        check(support==m['support'],'group support mismatch')
        self.group=rows
        return (self.pub,self.scope,rows)

# Offline V5.2.4. Never join pose by runtime_id or snapshot frame.
from concurrent.futures import ThreadPoolExecutor
DECODED='EDPT.DecodedVertices.V1.json'

def verify_vertex(v,a,g,n,t):
    check(len(v)==16+n*60 and struct.unpack_from('<8sII',v)==(b'EDPTDEC1',n,60),'decoded layout')
    check(len(a)==16+n*40 and struct.unpack_from('<8sII',a)==(b'EDPTATR1',n,40),'packed layout')
    check(len(g)==8+12*(n+t) and struct.unpack_from('<II',g)==(n,t*3),'geometry layout')
    check(np.frombuffer(g,'<u4',t*3,8+n*12).max()<n,'index')
    x=np.frombuffer(v,'<f4',offset=16).reshape(n,15)
    check(np.isfinite(x).all(),'finite')
    check(x[:,:3].tobytes()==g[8:8+n*12],'position/order')
    raw=np.frombuffer(a,'u1',offset=16).reshape(n,40)
    nt=(raw[:,[8,9,10,12,13,14]].astype(float)/127-1).astype('<f4')
    uv=(16*(raw.view('<u2')[:,[8,9,12,13,14,15]].astype(float)/32767-1)).astype('<f4')
    # B.x, B.z, B.w are three pairs
    check(np.array_equal(x[:,3:9],nt) and np.array_equal(x[:,9:],uv),'packed mismatch')
    # Zero normals are rejected per triangle in trace.hlsl.

import materials
class Attributes:
    color=False
    def __init__(self,root):
        self.root=root
        self.token=self.job=None
        self.next=0
    def read(self,rows):
        path=self.root/DECODED
        meta=lambda p:(p.stat().st_mtime_ns,p.stat().st_size,p.stat().st_ino)
        stamp=(rows,meta(path))
        check(stamp[1][1]<=8<<20,'manifest size')
        m=json.loads(path.read_bytes(),object_pairs_hook=fields)
        check(m['schema']=='edpt.decoded.vertices.v1' and m['complete'] is True and m['stride']==60,'snapshot layout')
        index={}
        for e in m['meshes']:
            k=e['geometry_id']
            index[k]=None if k in index else e
        plan={}
        tokens=[]
        for k,n,t in sorted(set(r for _,r in rows)):
            try:
                e=index.get(k)
                if not e:continue
                d,a=e['decoded_id'],e['packed_attributes']
                check(e['file']==d+'.vtx' and (n,t)==(e['vertices'],e['triangles']),'identity')
                files=[]
                for folder,key,ext,size in [('DecodedVertexCache',d,'.vtx',16+60*n),('AttributeCache',a,'.attr',16+40*n),('GeometryCache',k,'.mesh',8+12*(n+t))]:
                    check(re.fullmatch('[a-f0-9]{64}',key),'hash')
                    p=self.root/folder/(key+ext)
                    check(p.resolve(strict=True)==p.absolute(),'redirect')
                    info=meta(p)
                    check(info[1]==size,'size')
                    files.append((p,key,size,info))
                plan[k]=(n,t,files)
                tokens.append((k,files))
            except (KeyError,ValueError,TypeError,OSError):continue
        bindings={}
        if self.color:
            try:bindings=materials.plan(self.root,rows,plan)
            except Exception:pass
        try:glow=emissive.plan(self.root)
        except Exception:glow={}
        token=(stamp,tokens,bindings,glow)
        if token==self.token:return token,None,0
        buf=bytearray(69632)
        offsets={}
        for k,(n,t,files) in plan.items():
            try:
                check(len(buf)+60*n<=LIMIT,'vertex budget')
                blobs=[]
                for p,key,size,info in files:
                    with p.open('rb') as f:b=f.read(size+1)
                    check(len(b)==size and hashlib.sha256(b).hexdigest()==key and info==meta(p),'digest')
                    blobs.append(b)
                verify_vertex(*blobs,n,t)
                offsets[k]=len(buf)
                buf.extend(blobs[0][16:])
            except (ValueError,OSError) as err:print('fallback',k[:10],err)
        for i,(_,r) in enumerate(rows):struct.pack_into('<I',buf,i*4,offsets.get(r[0],0))
        check(meta(path)==stamp[1],'snapshot changed')
        if self.color:materials.pack(buf,rows,offsets,bindings,LIMIT)
        emissive.pack(buf,rows,offsets,glow,LIMIT)
        return token,buf,len(offsets)
    def poll(self,gpu,pool):
        if self.job and self.job.done():
            if self.identity==gpu.active:
                try:token,buf,total=self.job.result()
                except Exception as err:
                    token,buf,total=None,bytearray(4096) if gpu.matches else None,0
                    if self.token:print('vertex fallback',err)
                if buf is not None:gpu.vertices(buf,total)
                self.token=token
            self.job=None
        if not self.job and time.monotonic()>=self.next:
            if getattr(self,'identity',None)!=gpu.active:self.token=None
            self.identity=gpu.active
            self.job=pool.submit(self.read,gpu.active[2])
            self.next=time.monotonic()+1


class GPU(rx.Worker):
    size=(768,432)
    binary='main623.exe'
    def __enter__(self):
        self.slots={}
        self.used=0
        self.active=None
        self.stats=(0,0,0,0)
        self.p=subprocess.Popen([HOME/self.binary],cwd=HOME,stdin=subprocess.PIPE,stdout=subprocess.PIPE)
        try:check(self.p.stdout.read(4)==b'RDY1','GPU startup')
        except BaseException:
            self.__exit__()
            raise
        return self
    def commit(self,identity,feed):
        if identity==self.active:return
        rows=identity[2]
        ids=[x[0] for _,x in rows]
        new=list(dict.fromkeys(k for k in ids if k not in self.slots))
        size=sum(len(feed.pending[k]) for k in new)
        check(self.used+size<=LIMIT and len(self.slots)+len(new)<=2048,'GPU budget, restart renderer')
        slots=dict(self.slots)
        send=self.p.stdin.write
        send(struct.pack('<II',len(ids),len(new)))
        for k in new:
            slots[k]=len(slots)
            blob=feed.pending[k]
            send(struct.pack('<I',len(blob)));send(blob)
        send(struct.pack('<%dI'%len(ids),*(slots[k] for k in ids)))
        self.p.stdin.flush()
        ack=self.p.stdout.read(16)
        if len(ack)!=16:raise RuntimeError('GPU commit failed')
        stats=struct.unpack('<4I',ack)
        if stats!=(len(slots),self.stats[1]+1,len(ids),len(new)):raise RuntimeError('GPU ack')
        self.active,self.stats,self.slots=identity,stats,slots
        self.used+=size
        feed.pending.clear()
        print('BLAS=%d TLAS=%d instances=%d new=%d'%stats,'reused refs',len(ids)-len(new),flush=True)
        self.matches=self.emitcount=0
    def vertices(self,buf,total):
        self.p.stdin.write(struct.pack('<II',0xffffffff,len(buf)))
        self.p.stdin.write(buf)
        self.p.stdin.flush()
        if self.p.stdout.read(4)!=b'VTX1':raise RuntimeError('vertex upload')
        self.emitcount=int(np.count_nonzero(np.frombuffer(buf,'<u4',8192,36864)[::8])) if len(buf)>=69632 else 0
        self.matches=total
        print('decoded meshes',total,'bytes',len(buf),'AS',self.stats[:2],flush=True)
    def render(self,b,light=FALLBACK,fx=(0,0,-1)):
        self.p.stdin.write(struct.pack('<I',0)+b+light+struct.pack('<4f',*fx,0))
        self.p.stdin.flush()
        pixels=self.p.stdout.read(self.size[0]*self.size[1]*4)
        if len(pixels)!=self.size[0]*self.size[1]*4:raise RuntimeError('GPU frame failed')
        flags=np.frombuffer(pixels,dtype=np.uint8)[3::4]
        self.ms=struct.unpack('<d',self.p.stdout.read(8))[0]
        self.emit,self.secondary,self.secondary_emit=[np.count_nonzero(flags&bit) for bit in (16,32,64)]
        self.textured=np.count_nonzero(flags&8)
        self.smooth=np.count_nonzero(flags&2)
        self.hits=np.count_nonzero(flags&1)
        self.mask=flags&4
        self.shadows=np.count_nonzero(flags&4)
        return Image.frombytes('RGB',self.size,pixels,'raw','RGBX')

from receiver import (C,W,U,H,create,show,destroy,title,getdc,releasedc,alive,rect,peek,dispatch,snapshot,decode,SHIP,NAME)
class Reader:
    def __init__(self,name=NAME):
        self.name=name
        self.source=None
        self.high={}
        self.when=time.monotonic()
        self.blocked=None
        self.history=0
        self.last=0
        self.lastlabel='waiting'
        self.times=[]
    def poll(self):
        raw=snapshot(self.name)
        if isinstance(raw,str):
            if raw=='abandoned':self.blocked=True
            if raw=='busy':
                return ('stale busy' if time.monotonic()-self.when>1 else 'busy'),None
            self.source=None
            return raw,None
        if self.blocked is True:self.blocked=raw
        if self.blocked==raw:return 'abandoned snapshot',None
        try:
            with np.errstate(all='raise'):
                key,f,seq,support,b,aspect,eye=decode(raw)
        except (ValueError,np.linalg.LinAlgError,FloatingPointError,struct.error) as e:
            return 'reject '+str(e)+f' frame={SHIP.unpack_from(raw)[3]} support={SHIP.unpack_from(raw)[7]} invalid',None
        pid,session,flags=key
        label='LIVE' if flags==2 else 'SIM'
        prior=self.high.get((pid,session))
        if prior:
            if flags!=prior[1] or f<prior[0]:return 'reject source or frame regression',None
            if f==prior[0]:return (label+f' stale lastFrame={self.last} rx1s=0' if time.monotonic()-self.when>1 else 'duplicate'),None
        self.high[pid,session]=(f,flags)
        if len(self.high)>128:self.high.pop(next(iter(self.high)))
        self.when=time.monotonic()
        if self.source!=key:
            self.source=key
            self.history=0
            self.times=[]
            return f'{label} session={session} waiting for advancing frame',None
        self.support=support
        self.last=f
        self.history+=1
        self.aspect=aspect
        self.times.append(self.when)
        self.times=[t for t in self.times if t>self.when-1]
        xyz=','.join(f'{x:.3f}' for x in eye)
        self.lastlabel=f'{label} pid={pid} frame={f} valid support={support} local=({xyz}) rx1s={len(self.times)} session={session}'
        return self.lastlabel,b

class Native2x(GPU):
    size=(1536,864)
    binary='main2x.exe'

def run(seconds=0,headless=False,name=NAME,root=SHARED,gray=False,sign=-1,hdr=.001,gain=1,bounce=1,scale=1):
    import diagnostic
    from types import SimpleNamespace
    args=SimpleNamespace(scale=scale,seconds=seconds,headless=headless,freeze='none',gray=gray,
                         sign=sign,hdr=hdr,gain=gain,bounce=bounce)
    return diagnostic.run(args,GPU,root,name,production=True)

if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser()
    p.add_argument('--headless',action='store_true')
    p.add_argument('--seconds',type=int,default=0)
    p.add_argument('--gray',action='store_true')
    p.add_argument('--sign',type=int,choices=(-1,1),default=-1)
    p.add_argument('--hdr',type=float,default=.001)
    p.add_argument('--gain',type=float,default=1)
    p.add_argument('--bounce',type=int,choices=(0,1),default=1)
    p.add_argument('--scale',type=int,choices=(1,2),default=1)
    a=p.parse_args()
    if not 0<=a.gain<=100:p.error('gain outside 0..100')
    if not 0<=a.hdr<=100:p.error('HDR outside 0..100')
    try:run(a.seconds,a.headless,gray=a.gray,sign=a.sign,hdr=a.hdr,gain=a.gain,bounce=a.bounce,scale=a.scale)
    except KeyboardInterrupt:pass
