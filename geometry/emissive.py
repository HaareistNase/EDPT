import hashlib,json,math,re,struct,time
from pathlib import Path
from PIL import Image
from sunlight import read,unique,vector
from materials import stamp,require

def plan(root):
    p=root/'EDPT.Emissive.V1.json'
    info=stamp(p)
    require(info[1]<4<<20)
    with p.open('rb') as f:m=json.loads(f.read(4<<20),object_pairs_hook=unique)
    require(m['schema']=='edpt.emissive.v1' and m['static_snapshot'] is True and m['preview_only'] is True)
    result={}
    for e in m['entries']:
        if e.get('status') not in ('static_preview','animated_preview'):continue
        try:
            k=e['geometry_id']
            if k in result:
                result[k]=None
                continue
            tid=e['texture_id']
            require(re.fullmatch('[0-9a-f]{64}',tid) and e['texture_file']=='TextureCache/'+tid+'.dds')
            require(e['uv_set_verified'] is True and e['uv_set']==0 and e['cache_verified'] is True)
            anim=e['status']=='animated_preview'
            s=e['snapshot'] if anim else e
            rgb=vector(s['rgb_scaled'],3)
            require(min(rgb)>=0 and max(rgb)<1e6)
            # The current contract uses identity UV transforms only.
            require((s['uv_scale']+s['uv_offset'] if anim else s['uv_scale_offset'])==[1,1,0,0])
            count=e['array_size'] if anim else 1
            require(count==(3 if anim else 1) and type(s['slice'])==int and 0<=s['slice']<count)
            path=root/e['texture_file']
            result[k]=(path,stamp(path),tid,count,s['slice'],rgb,e.get('slice_hashes'))
        except (KeyError,OSError,ValueError,TypeError,RuntimeError,OverflowError):continue
    return result

def pack(buf,rows,offsets,entries,limit):
    cache={}
    for i,(_, (k,n,t)) in enumerate(rows):
        if k not in offsets or not entries.get(k):continue
        p,info,tid,count,slice0,rgb,hashes=entries[k]
        try:
            require(stamp(p)==info and info[1]<=16<<20)
            if tid not in cache:
                with p.open('rb') as f:b=f.read(info[1]+1)
                require(len(b)==info[1] and hashlib.sha256(b).hexdigest()==tid)
                require(b[:8]==b'DDS |\0\0\0' and b[84:88]==b'DX10')
                h,w,size,depth,mips=struct.unpack_from('<5I',b,12)
                require(0<w<=4096 and 0<h<=4096 and depth==0 and mips==1)
                require(struct.unpack_from('<5I',b,128)==(72,3,0,count,0))
                stride=((w+3)//4)*((h+3)//4)*8
                require(len(b)==148+count*stride and len(buf)+4*w*h*count<=limit)
                layers=[b[148+j*stride:148+(j+1)*stride] for j in range(count)]
                digests=[hashlib.sha256(layer).hexdigest() for layer in layers]
                data=b''.join(Image.frombytes('RGBA',(w,h),layer,'bcn',(1,'BC1')).tobytes() for layer in layers)
                cache[tid]=(len(buf),w,h,digests)
                buf.extend(data)
            off,w,h,ds=cache[tid]
            require(count==len(ds) and (count==1 or hashes==ds))
            struct.pack_into('<4I3fI',buf,36864+32*i,off,w,h,count,*rgb,slice0)
        except (ValueError,OSError,RuntimeError,struct.error):continue

class Clock:
    def __init__(self,root,gain=1,bounce=1):
        self.path=root/'EDPT.Emissive.Clock.V1.json'
        self.control=Path(__file__).with_name('emission-control.json')
        self.started=time.time_ns()
        self.scope=None
        self.gain,self.bounce=gain,bounce
        self.status='SNAP'
    def tune(self):
        try:
            t,m=read(self.control)
            if t>self.started:
                g,b=m['gain'],m['bounce']
                require(type(g) in (int,float) and 0<=g<=100 and type(b)==int and b in (0,1))
                self.gain,self.bounce,self.started=g,b,t
        except (KeyError,OSError,ValueError,TypeError,RecursionError):pass
    def sample(self,scope,frame):
        self.tune()
        if scope!=self.scope:
            self.scope,self.last,self.when=scope,0,0
        try:
            t,m=read(self.path)
            require(m['schema']=='edpt.emissive.clock.v1' and m['active'] is True and m['preview_only'] is True)
            ids=tuple(m[k] for k in ('pid','session','frame'))
            require(all(type(x)==int and x>0 for x in ids) and ids[:2]==scope)
            f=ids[2]
            require(0<=time.time()-t/1e9<=.5 and 0<=frame-f<=60 and f>=self.last)
            s=m['slice']
            v=m['shader_time']
            require(type(s)==int and type(v) in (int,float) and math.isfinite(v) and v>=0 and s==math.floor(v/6)%3)
            now=time.monotonic()
            if f>self.last:self.last,self.when=f,now
            require(now-self.when<=.5)
            self.status=f'CLK?{s}'
        except (OSError,ValueError,KeyError,TypeError,OverflowError,RecursionError):
            self.status='SNAP'
            s=-1
        return self.gain,self.bounce,s
    def label(self):
        return f'E={self.gain:g} B={self.bounce} {self.status}'

