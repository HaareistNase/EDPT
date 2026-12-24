"""Read-only light and docking signals. Never write into SHARED or the game."""
from pathlib import Path
import math,os,time,struct,json,collections
GAME=Path(os.environ.get('EDPT_GAME',r'D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64'))
JOURNAL=Path(os.environ.get('EDPT_JOURNAL',str(Path.home()/'Saved Games/Frontier Developments/Elite Dangerous')))
class Tail:
    def __init__(self):
        self.identity=None;self.pos=0;self.part=b''
    def lines(self,p):
        try:
            st=p.stat()
            key=(p,st.st_ino)
            if self.identity!=key or st.st_size<self.pos or st.st_size-self.pos>1048576:
                self.identity=key;self.pos=max(0,st.st_size-524288);self.part=b''
            if st.st_size==self.pos:return []
            with p.open('rb') as f:
                f.seek(self.pos);data=f.read(1048576);self.pos=f.tell()
            parts=(self.part+data).split(b'\n')
            self.part=parts.pop()[-8192:]
            return parts
        except OSError:return []

def unit(v):
    mag=math.sqrt(sum(x*x for x in v))
    if not math.isfinite(mag) or abs(mag-1)>.02:raise ValueError('direction')
    return [x/mag for x in v]
def local(d,q):
    x,y,z,w=unit(q)
    def cross(a,b):return [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
    u=(-x,-y,-z);t=[2*s for s in cross(u,d)];v=cross(u,t)
    return unit([d[i]+w*t[i]+v[i] for i in range(3)])

class Sun:
    def __init__(self,src=GAME/'edpt_ship_v51_identity.csv'):
        self.src=src;self.tail=Tail();self.samples=collections.deque(maxlen=256)
        self.note='WAIT';self.tick=0
    def update(self,cam):
        now=time.monotonic()
        if now>=self.tick:
            self.tick=now+.008
            for line in self.tail.lines(self.src):
                if b',light63,' not in line:continue
                try:
                    row=line.split(b',')
                    if len(row)!=14 or row[2]!=b'light63':continue
                    key=(int(row[3]),int(row[0]),2)
                    if key!=cam.key:continue
                    d=unit(list(map(float,row[4:7])))
                    c=list(map(float,row[7:10]))
                    if not all(math.isfinite(x) and 0<=x<1e10 for x in c):continue
                    self.samples.append((key,int(row[1]),d,c,now))
                except (ValueError,OverflowError):continue
        for key,f,d,c,ts in reversed(self.samples):
            if key==cam.key and 0<=cam.frame-f<=90 and now-ts<1.0:
                self.note=f'light63 -{cam.frame-f}F'
                return local(d,cam.quat),c
        self.note='kein frisches light63'
        return [0,1,0],[0,0,0]

class Context:
    def __init__(self,forced='auto',folder=JOURNAL):
        self.forced=forced;self.folder=folder;self.tail=Tail()
        self.tick=0;self.mode='space';self.until=0
    def update(self):
        if self.forced!='auto':return self.forced
        now=time.time()
        if now>=self.tick:
            self.tick=now+.6
            try:
                p=max(self.folder.glob('Journal*.log'),key=lambda f:f.stat().st_mtime)
                for row in self.tail.lines(p):
                    try:
                        e=json.loads(row);kind=e['event']
                        if kind in ('Docked','Location') and e.get('Docked',True):
                            self.mode='hangar';self.until=0
                        elif kind in ('Undocked','DockingRequested','DockingGranted'):
                            from datetime import datetime
                            self.until=datetime.fromisoformat(e['timestamp'].replace('Z','+00:00')).timestamp()+(90 if kind=='Undocked' else 420)
                            self.mode='station'
                        elif kind in ('SupercruiseEntry','FSDJump','Location','DockingCancelled','DockingDenied','Shutdown'):
                            self.mode='space';self.until=0
                    except (ValueError,KeyError,TypeError):continue
                state=self.folder/'Status.json'
                if now-state.stat().st_mtime<120:
                    flags=int(json.loads(state.read_bytes())['Flags'])
                    if flags&1:self.mode='hangar';self.until=0
                    elif flags&16:self.mode='space';self.until=0
                    elif self.mode=='hangar':self.mode='space'
            except (OSError,ValueError,KeyError,TypeError):pass
        if self.until and now>self.until:self.mode='space';self.until=0
        return self.mode

class Lighting:
    def __init__(self,mode='auto',sign=-1):
        self.sun=Sun();self.context=Context(mode);self.sign=sign
        self.last=0;self.blend=None;self.note='WAIT'
    def sample(self,cam):
        scene=self.context.update()
        d,c=self.sun.update(cam)
        now=time.monotonic()
        target=float(scene!='space')
        if self.blend is None:self.blend=target
        self.blend+=(target-self.blend)*(1-math.exp(-max(0,now-self.last)*2))
        self.last=now
        gain=(1/256)*{'hangar':0,'station':.42,'space':1}[scene]
        self.note=scene+' / '+self.sun.note
        return ('hangar' if scene=='hangar' else 'station'),struct.pack('<8f',*[self.sign*x for x in d],self.blend,*c,gain)
