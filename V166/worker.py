from geometry import GPU,FALLBACK,struct,np,Image

class Preview96(GPU):
    binary='v96x1.exe'
    reflection=1
    fixture=0
    effects=3
    depth=4
    jitter=True
    seed=0
    filter_on=True
    reproject=True
    output=0
    published=ack=0
    def connect(self,test=False,mirror=False):
        mode=(2 if mirror else 3) if test else 1
        self.p.stdin.write(struct.pack('<II',0xfffffffe,mode))
        self.p.stdin.flush()
        if self.p.stdout.read(4)!=b'V73!':
            raise RuntimeError('Bildbruecke belegt oder nicht verfuegbar. Andere DXR-Produzenten beenden.')
        self.output=mode
    def readback(self):
        self.p.stdin.write(struct.pack('<I',0xfffffffd))
        self.p.stdin.flush()
        w,h=getattr(self,'internal',self.size)
        return Image.frombytes('RGB',(w,h),self.p.stdout.read(w*h*4),'raw','RGBX')
    def render(self,b,light=FALLBACK,fx=(0,0,-1)):
        if self.fixture!=0:raise ValueError('material')
        options=(self.effects<<19)|(self.reflection<<14)|(self.fixture<<15)
        if not (1<=self.depth<=8 and 0<=self.seed<=511):raise ValueError('path settings')
        if self.depth and not self.fixture:
            options|=self.depth|(self.seed<<4)|(int(self.jitter)<<13)
        if self.filter_on:options|=4194304
        if self.reproject:options|=8388608
        if getattr(self,'counters',False):options|=262144
        self.p.stdin.write(struct.pack('<I',0)+b+light+struct.pack('<4f',*fx,options))
        self.p.stdin.flush()
        if self.output in (1,3):
            self.ms,self.samples,self.published,self.ack=struct.unpack('<dIQQ',self.p.stdout.read(28))
            return None
        if getattr(self,'mapped103',False):
            if self.p.stdout.read(4)!=b'GPU2':raise RuntimeError('GPU return queue')
            notify=getattr(self,'queued167',None)
            if notify:notify()
            self.hit,self.ms,self.samples=struct.unpack('<IdI',self.p.stdout.read(16))
            self.parts=struct.unpack('<4d',self.p.stdout.read(32))
            self.grid188=struct.unpack('<9d',self.p.stdout.read(72))
            return
        pixels=self.p.stdout.read(self.size[0]*self.size[1]*4)
        if len(pixels)!=self.size[0]*self.size[1]*4:raise RuntimeError('GPU frame failed')
        if getattr(self,'raw_only',False):
            self.ms,self.samples=struct.unpack('<dI',self.p.stdout.read(12));self.raw=pixels;return
        flags=np.frombuffer(pixels,dtype=np.uint8)[3::4]
        self.ms,self.samples=struct.unpack('<dI',self.p.stdout.read(12))
        if self.output==2:
            self.published,self.ack=struct.unpack('<QQ',self.p.stdout.read(16))
            self.parts=struct.unpack('<4d',self.p.stdout.read(32))
        self.emit,self.secondary,self.secondary_emit=[np.count_nonzero(flags&bit) for bit in (16,32,64)]
        self.textured=np.count_nonzero(flags&8)
        self.smooth=np.count_nonzero(flags&2)
        self.hits=np.count_nonzero(flags&1)
        self.reflected=np.count_nonzero(flags&128)
        self.raw=pixels
        self.mask=flags&4
        self.shadows=np.count_nonzero(flags&4)
        return Image.frombytes('RGB',self.size,pixels,'raw','RGBX')

class Large96(Preview96):
    binary='v96x2.exe'
    size=(1536,864)


class Ultra96(Large96):
    binary='v96x4.exe'
    size=(3072,1728)

class Native103(Large96):
    binary="v96x5.exe"
    size=(3840,2160)
