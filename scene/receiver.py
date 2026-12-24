import ctypes as C, ctypes.wintypes as W
import os, time, struct, json, hashlib, subprocess, argparse
from pathlib import Path
import numpy as np
from PIL import Image, ImageWin

HOME=Path(__file__).resolve().parent
NAME=r'Local\EDPT.Scene.V1'
SHIP=struct.Struct('<8sIIQQIIII8d')
assert SHIP.size==112
CAP=Path(r'D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64\edpt-captures\scene_22992_14206')
DEFAULT_CAP=CAP
LABEL='rigid 22992_14206 | heuristic'
FMT=struct.Struct('<8sIIQQII3d3d64d')
assert FMT.size==600
K=C.WinDLL('kernel32',use_last_error=True)
U=C.WinDLL('user32',use_last_error=True)
H=C.c_void_p
I=C.c_int
D=W.DWORD
S=C.c_wchar_p

def api(lib,name,result,*args):
    f=getattr(lib,name)
    f.restype=result
    f.argtypes=args
    return f

mutex=api(K,'OpenMutexW',H,D,I,S)
mapping=api(K,'OpenFileMappingW',H,D,I,S)
view=api(K,'MapViewOfFile',H,H,D,D,D,C.c_size_t)
unmap=api(K,'UnmapViewOfFile',I,H)
wait=api(K,'WaitForSingleObject',D,H,D)
release=api(K,'ReleaseMutex',I,H)
close=api(K,'CloseHandle',I,H)

def snapshot(name):
    # Never hold a reference between polls. F10-off must remove the channel.
    m=mutex(0x100001,0,name+'.Mutex')
    if not m:
        code=C.get_last_error()
        return 'disconnected' if code==2 else f'mutex unavailable {code}'
    h=p=None
    try:
        h=mapping(4,0,name)
        if not h:return 'mapping unavailable'
        p=view(h,4,0,0,712)
        if not p:return 'map error'
        status=wait(m,0)
        if status==258:return 'busy'
        if status not in (0,128):return 'wait error'
        try:
            if status==128:return 'abandoned'
            return C.string_at(p,712)
        finally:
            if not release(m):raise C.WinError(C.get_last_error())
    finally:
        if p:unmap(p)
        if h:close(h)
        close(m)

def check(ok,reason):
    if not ok:raise ValueError(reason)

def prepare():
    glb=CAP/'edpt_rigid_v32.glb'
    b=glb.read_bytes()
    meta=json.loads(glb.with_suffix('.json').read_bytes())
    if CAP==DEFAULT_CAP:check(hashlib.sha256(b).hexdigest()=='1d146fea9810692b999a8be9df737f7d84e92b11861e07bad9f3e36aca983dad','unexpected asset')
    check(meta['coordinate_system']=='raw Cobra model-local; no axis conversion' and (CAP!=DEFAULT_CAP or meta['capture']['begin']=='14206'),'wrong space')
    jsize=struct.unpack_from('<I',b,12)[0]
    j=json.loads(b[20:20+jsize])
    check(glb.name=='edpt_rigid_v32.glb' and b[:4]==b'glTF' and len(j['nodes'])==len(j['meshes'])==1 and set(j['nodes'][0])=={'mesh','name'} and j['nodes'][0]['mesh']==0 and j['meshes'][0]['primitives']==[dict(attributes={'POSITION':0},indices=1,mode=4)],'layout')
    check([(a['componentType'],a['type'],a['bufferView'],a.get('byteOffset',0)) for a in j['accessors']]==[(5126,'VEC3',0,0),(5125,'SCALAR',1,0)],'accessors')
    nv,ni=(a['count'] for a in j['accessors'])
    check(nv==meta['vertices'] and ni==3*meta['triangles'],'counts')
    check(0<nv<=2000000 and 0<ni<=4000000 and ni%3==0 and [w.get('byteOffset',0) for w in j['bufferViews']]==[0,nv*12] and all('byteStride' not in w for w in j['bufferViews']),'group bounds')
    buf=b[28+jsize:]
    check(np.isfinite(np.frombuffer(buf,'<f4',count=nv*3)).all(),'vertices')
    check(len(buf)==12*nv+4*ni and np.frombuffer(buf,'<u4',offset=nv*12).max()<nv,'indices')
    (HOME/'group.dat').write_bytes(struct.pack('<II4f',nv,ni,0,0,0,300)+buf)
    print(LABEL,nv,ni//3,'support',meta['support'],flush=True)
    return meta

def model(q,scale,position):
    norm=np.linalg.norm(q)
    check(abs(norm-1)<.001,'quaternion')
    check(1e-6<scale<1e6,'scale')
    x,y,z,w=q/norm
    s=np.eye(4)
    s[:3,:3]=scale*np.array([
        [1-2*(y*y+z*z),2*(x*y+w*z),2*(x*z-w*y)],
        [2*(x*y-w*z),1-2*(x*x+z*z),2*(y*z+w*x)],
        [2*(x*z+w*y),2*(y*z-w*x),1-2*(x*x+y*y)]])
    s[3,:3]=position
    return s

def decode(raw):
    check(len(raw)==712,'length')
    magic,version,size,f,session,owner,valid,support,reserved,*pose=SHIP.unpack_from(raw)
    check((magic,version,size)==(b'EDPTSHIP',1,112),'ship header')
    check(valid==1 and session and support and reserved==0,'invalid ship')
    check(np.isfinite(pose).all(),'nonfinite pose')
    s=model(np.array(pose[3:7]),pose[7],pose[:3])
    a=FMT.unpack_from(raw,112)
    check(a[:3]==(b'EDPTCAM1',1,600),'camera header')
    seq,frame,flags,pid=a[3:7]
    check(pid==owner and f==frame,'pair mismatch')
    check(pid and frame and flags in (1,2),'metadata')
    check(np.isfinite(a[7:]).all(),'nonfinite')
    pos=np.array(a[10:13])
    v,p,vp,iv=np.array(a[13:]).reshape(4,4,4)
    r=v[:3,:3]
    check(np.array_equal(v[:,3],[0,0,0,1]) and np.max(abs(r.T@r-np.eye(3)))<=.002 and np.linalg.det(r)>.99,'rotation')
    check(np.allclose(v[3,:3],-pos@r,rtol=1e-10,atol=1e-7),'position')
    sx,sy,n=p[0,0],p[1,1],p[3,2]
    check(0<sx and 0<sy and 0<n<=1 and np.array_equal(p,[[sx,0,0,0],[0,sy,0,0],[0,0,0,1],[0,0,n,0]]),'projection')
    check(np.allclose(v@p,vp,rtol=1e-9,atol=1e-8),'VP')
    inv=np.linalg.inv(vp)
    # V1.1 uses transpose as inverse of a nearly orthogonal rotation.
    expected=np.zeros((4,4))
    expected[0,:3]=r[:,0]/sx
    expected[1,:3]=r[:,1]/sy
    expected[2]=np.r_[pos,1]/n
    expected[3,:3]=r[:,2]
    check(np.allclose(iv,expected,rtol=.00001,atol=.00001) or np.allclose(iv,inv,rtol=1e-8,atol=1e-8),'inverse')
    c=np.linalg.inv(v)
    c[3,:3]=pos+np.array(a[7:10])
    local=c@np.linalg.inv(s)
    iv= np.linalg.inv(p)@local
    basis=np.array([iv[0],iv[1],iv[2]+iv[3],iv[3]])
    basis[[0,1,3],3]=0
    check(np.isfinite(basis).all() and np.max(abs(local))<1e5 and np.max(abs(basis))<1e12 and .1<sy/sx<10,'range')
    return (pid,session,flags),frame,seq,support,basis.astype('<f4').tobytes(),sy/sx,local[3,:3]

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
        self.last=f
        self.history+=1
        self.aspect=aspect
        self.times.append(self.when)
        self.times=[t for t in self.times if t>self.when-1]
        xyz=','.join(f'{x:.3f}' for x in eye)
        self.lastlabel=f'{label} pid={pid} frame={f} valid support={support} local=({xyz}) rx1s={len(self.times)} session={session}'
        return self.lastlabel,b

class Worker:
    def __enter__(self):
        self.p=subprocess.Popen([HOME/'main.exe'],cwd=HOME,stdin=subprocess.PIPE,stdout=subprocess.PIPE)
        try:check(self.p.stdout.read(4)==b'RDY1','GPU startup')
        except BaseException:
            self.__exit__()
            raise
        return self
    def render(self,b):
        check(len(b)==64,'constants')
        self.p.stdin.write(b)
        self.p.stdin.flush()
        pixels=self.p.stdout.read(768*432*4)
        check(len(pixels)==768*432*4,'GPU disconnected')
        return Image.frombytes('RGB',(768,432),pixels,'raw','RGBX')
    def __exit__(self,*args):
        self.p.stdout.close()
        try:self.p.stdin.close()
        except BrokenPipeError:pass
        try:self.p.wait(6)
        except subprocess.TimeoutExpired:
            self.p.kill()
            self.p.wait()
        if not args or args[0] is None:check(self.p.returncode==0,'GPU failure')

create=api(U,'CreateWindowExW',H,D,S,S,D,I,I,I,I,H,H,H,H)
show=api(U,'ShowWindow',I,H,I)
destroy=api(U,'DestroyWindow',I,H)
title=api(U,'SetWindowTextW',I,H,S)
getdc=api(U,'GetDC',H,H)
releasedc=api(U,'ReleaseDC',I,H,H)
alive=api(U,'IsWindow',I,H)
rect=api(U,'GetClientRect',I,H,H)
peek=api(U,'PeekMessageW',I,H,H,D,D,D)
dispatch=api(U,'DispatchMessageW',C.c_ssize_t,H)

def run(seconds=0,headless=False,name=NAME):
    reader=Reader(name)
    win=None
    last=''
    dib=None
    count=changes=0
    prev=None
    import contextlib
    with contextlib.ExitStack() as stack:
        gpu=None
        try:
            if not headless:
                win=create(0x08000000,'STATIC','EDPT | waiting',0x00ca0000,50,60,790,480,None,None,None,None)
                if not win:raise C.WinError(C.get_last_error())
                show(win,4)
            start=time.monotonic()
            while not seconds or time.monotonic()-start<seconds:
                tick=time.monotonic()
                if win:
                    msg=W.MSG()
                    while peek(C.byref(msg),None,0,0,1):
                        if msg.message==0x10: return
                        dispatch(C.byref(msg))
                    if not alive(win):return
                state,data=reader.poll()
                if data:
                    if gpu is None:
                        prepare()
                        gpu=stack.enter_context(Worker())
                    img=gpu.render(data)
                    if seconds:
                        buf=img.tobytes()
                        changes+=int(prev is not None and prev!=buf)
                        prev=buf
                    count+=1
                    dib=ImageWin.Dib(img)
                if state not in ('busy','duplicate') and state!=last:
                    if not data:dib=None
                    print(time.strftime('%H:%M:%S'),state,flush=True)
                    if win:title(win,state+' | '+LABEL)
                    last=state
                if win:
                    r=W.RECT()
                    rect(win,C.byref(r))
                    dc=getdc(win)
                    try:
                        U.FillRect(H(dc),C.byref(r),H(4))
                        if dib and r.right and r.bottom:
                            width=max(1,min(r.right,round(r.bottom*reader.aspect)))
                            height=max(1,min(r.bottom,round(width/reader.aspect)))
                            x,y=(r.right-width)//2,(r.bottom-height)//2
                            dib.draw(dc,(x,y,x+width,y+height))
                    finally:releasedc(win,dc)
                time.sleep(max(.001,1/30-time.monotonic()+tick))
        finally:
            if win and alive(win):destroy(win)
            if seconds:print(f'frames={count} changed transitions={changes}')

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--seconds',type=float,default=0)
    p.add_argument('--headless',action='store_true')
    p.add_argument('--group',type=Path)
    a=p.parse_args()
    if a.group:
        check(a.group.name=='edpt_rigid_v32.glb','use only raw V3.2 group GLB')
        CAP=a.group.resolve().parent
        LABEL='rigid '+CAP.name+' | heuristic'
        prepare()
    print('Scene.V1',LABEL,'rx1s=accepted distinct packets in past second, not game FPS',flush=True)
    try:run(a.seconds,a.headless)
    except KeyboardInterrupt:pass


