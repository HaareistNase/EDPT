import json,math,struct,time
from pathlib import Path

FALLBACK=struct.pack('<8f',-.4,.7,-.6,0,1,1,1,1)
def vector(v,n):
    if type(v)!=list or len(v)!=n or any(type(x) not in (float,int) or not math.isfinite(x) for x in v):raise ValueError()
    return v

def unique(pairs):
    if len(dict(pairs))!=len(pairs):raise ValueError()
    return dict(pairs)

def read(path):
    with path.open('rb') as f:
        import os
        s=os.fstat(f.fileno())
        if s.st_size>8192:raise ValueError()
        return s.st_mtime_ns,json.loads(f.read(8193),object_pairs_hook=unique)

class Light:
    def __init__(self,root,sign=-1,hdr=.001,control=None):
        self.path=root/'EDPT.Lights.V1.json'
        self.control=control or Path(__file__).with_name('light-control.json')
        self.started=time.time_ns()
        self.sign,self.hdr=sign,hdr
        self.scope=None
        self.last=self.updated=0
        self.status='DEFAULT waiting'
    def tune(self):
        try:
            t,m=read(self.control)
            if t<=self.started:return
            s,k=m['sign'],m['hdr']
            if type(s)==int and s in (-1,1) and type(k) in (int,float) and 0<=k<=100:
                self.sign,self.hdr,self.started=s,k,t
        except (OSError,ValueError,KeyError,TypeError,RecursionError):pass
    def label(self):
        return f'V6.3 {self.status} sign={self.sign:+d} HDR={self.hdr:g}'
    def fallback(self,reason):
        self.status='DEFAULT '+reason
        return FALLBACK
    def sample(self,scope,frame):
        self.tune()
        if scope!=self.scope:
            self.scope=scope
            self.last=self.updated=0
        try:
            stamp,m=read(self.path)
            if m['schema']!='edpt.lights.v1' or m['preview_only'] is not True:raise ValueError()
            if m['active'] is not True or m['renderer_ready'] is not True:return self.fallback('inactive')
            if m['type']!='directional':raise ValueError()
            ids=tuple(m[k] for k in ('pid','session','frame'))
            if any(type(i)!=int or i<=0 for i in ids):raise ValueError()
            if ids[:2]!=scope:return self.fallback('scope')
            f=ids[2]
            if not 0<=time.time()-stamp/1e9<=.75 or not 0<=frame-f<=90 or f<self.last:return self.fallback('age/frame')
            d=vector(m['direction_ship'],3)
            c=vector(m['color_rgb'],3)
            q=vector(m['ship_quaternion_xyzw'],4)
            w=vector(m['direction_world'],3)
            n=math.hypot(*d)
            if abs(n-1)>.02 or abs(math.hypot(*w)-1)>.02 or abs(math.hypot(*q)-1)>.001 or min(c)<0 or max(c)>1e12:raise ValueError()
            now=time.monotonic()
            if f>self.last:self.last,self.updated=f,now
            if now-self.updated>.75:return self.fallback('stalled')
            self.status=f'SUN f{f} lag={frame-f}'
            return struct.pack('<8f',*(x*self.sign/n for x in d),1,*c,self.hdr)
        except OSError:return self.fallback('missing')
        except (ValueError,KeyError,TypeError,OverflowError,RecursionError):return self.fallback('invalid')

