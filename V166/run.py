from pathlib import Path
import sys,os,zipfile,json,hashlib,struct
HERE=Path(__file__).resolve().parent
os.chdir(HERE)
DOT=Path(os.environ.get('EDPT_DOT','E:/KI/EDPT/DOT'))
sys.path.insert(0,str(DOT/'geometry'))
from diagnostic import *
from worker import Native103,Preview96,Large96,Ultra96
import geometry
src=DOT/'geometry/simulation'
rows=entries(dict(json.loads((src/'baseline.json').read_bytes()),complete_candidate=True))
_,buf,n=Attributes(SHARED).read(rows)
assert len(rows)==n==33
def archive(v,file):
    p,=DOT.glob('EDPT_V'+v+'_*.zip')
    with zipfile.ZipFile(p) as z:return json.loads(z.read(file))
def routes(v):
    return {m['geometry_id']:m for m in archive(v,'routing_v'+v+'.json')['meshes']}
allm,special=routes('84'),routes('86')
assert set(allm)=={r[0] for _,r in rows}
assert archive('89','routing_v89.json')['mesh']==next(m for m in special.values() if m['runtime_id']==4)
for version in ('87','88'):
    data=archive(version,'routing_v'+version+'.json')
    for num,m in data['meshes'].items():
        s=special[m['geometry_id']]
        assert s['cb2']==data['cb2'] and m['slots']=={str(x['slot']):x['texture_id_candidate'] for x in s['slots']}
pool={}
def texture(key):
    if key in pool:return pool[key]
    raw=(SHARED/'TextureCache'/(key+'.dds')).read_bytes()
    assert hashlib.sha256(raw).hexdigest()==key and raw[84:88]==b'DX10'
    h,w=struct.unpack_from('<II',raw,12)
    fmt,dim,_,layers,_=struct.unpack_from('<5I',raw,128)
    assert dim==3 and layers==1 and max(w,h)<=4096
    if fmt in (28,87):
        im=Image.frombytes('RGBA',(w,h),raw[148:],'raw','BGRA' if fmt==87 else 'RGBA')
    else:
        bc,mode={71:(1,'RGBA'),72:(1,'RGBA'),80:(4,'L'),83:(5,'RGB'),98:(7,'RGBA'),99:(7,'RGBA')}[fmt]
        im=Image.frombytes(mode,(w,h),raw[148:],'bcn',(bc,'BC'+str(bc))).convert('RGBA')
    info=(len(buf),w,h,int(fmt in (72,99)))
    buf.extend(im.tobytes());pool[key]=info
    return info
report=[]
with zipfile.ZipFile(DOT.parent/'edpt/UPLOAD/EDPT_V821_report.zip') as z:
    constants={}
    for name in z.namelist():
        if not name.endswith('.bin'):continue
        _,num,h=name[:-4].split('_')
        raw=z.read(name)
        assert constants.setdefault((int(num),h),raw)==raw
for i,(_, (key,count,_)) in enumerate(rows):
    m=allm[key];rid=m['runtime_id']
    table=4096+i*256
    kind={4:4,14:2,15:2,16:3,17:3,18:3,19:3}.get(rid,1)
    if kind==1:
        roles={s['role']:s['candidate_texture_id'] for s in m['roles']}
        slots={0:roles.get('metallic_input') or roles['scalar_input'],1:roles['normal_xy'],2:roles.get('base_color_input') or roles['color_or_specular_input']}
        if 'detail_scalar' in roles:
            slots.update({3:roles['detail_scalar'],4:roles['detail_normal_xy']})
            values=struct.unpack_from('<12f',constants[rid,m['shader_hash']])
            struct.pack_into('<4f',buf,table+240,values[6],values[11],values[3],1 if rid==5 else 2)
    else:slots={s['slot']:s['texture_id_candidate'] for s in special[key]['slots']}
    struct.pack_into('<II',buf,table,kind,rid)
    for slot,k in slots.items():struct.pack_into('<4I',buf,table+16+slot*16,*texture(k))
    report.append(dict(instance=i,geometry_id=key,mesh=rid,kind=kind,slots=slots,shader=m["shader_hash"],detail=struct.unpack_from("<4f",buf,table+240)))
assert sorted(m['mesh'] for m in report)==list(range(1,34)) and len(buf)<256<<20
print('textures',len(pool),'bytes',len(buf))
Path('routes.json').write_text(json.dumps(report,indent=2))

def packet(frame,session,support,angle=0,viewpose=None,aspect=16/9):
    c=np.eye(4)
    c[3,:3]=[0,1.11828511,2.23944615]
    a,b=np.cos(angle),np.sin(angle)
    c[:3,:3]=[[a,0,-b],[0,1,0],[b,0,a]]
    if viewpose is not None:c=viewpose
    v=np.linalg.inv(c)
    p=np.array([[1.73205084/aspect,0,0,0],[0,1.73205084,0,0],[0,0,0,1],[0,0,.025,0]])
    vp=v@p
    return SHIP.pack(b'EDPTSHIP',1,112,frame,session,os.getpid(),1,support,0,0,0,0,0,0,0,1,1)+rx.FMT.pack(
        b'EDPTCAM1',1,600,frame,frame,1,os.getpid(),0,0,0,*c[3,:3],*v.flat,*p.flat,*vp.flat,*np.linalg.inv(vp).flat)
pose=decode(packet(3,1,33))[4]
sun=json.loads((src/'sun63.json').read_bytes())
light=struct.pack('<8f',*[-x for x in sun['direction_ship']],1,*sun['color_rgb'],.001)
gain=float(os.environ.get('EDPT90_GAIN','0.002'))
word=int(os.environ.get('EDPT90_WORD','0'),0)
if not (0<=gain<=1000 and (word==0 or 0x80000000<=word<=0xffffffff)):raise ValueError('gain or unavailable slice')
with zipfile.ZipFile(DOT.parent/'edpt/UPLOAD/EDPT_V85_TangentSpace_report.zip') as z:
    signs={m['geometry_id']:m for m in json.loads(z.read('tangent_report.json'))['meshes']}
    for i,(_, (key,count,_)) in enumerate(rows):
        table=4096+256*i
        entry=signs[key]
        raw=z.read(entry['file'])
        assert len(raw)==count and hashlib.sha256(raw).hexdigest()==entry['sha256']
        struct.pack_into('<II',buf,table+8,len(buf),word)
        buf.extend(np.frombuffer(raw,'i1').astype('<f4').tobytes())
        if report[i]['kind']==3:
            for j,L in enumerate(special[key]['cb2'][23:27]):struct.pack_into('<4f',buf,table+176+16*j,*L)
        if report[i]['kind']==4:struct.pack_into('<I',buf,4000,table);struct.pack_into('<f',buf,table+192,gain)
geometry.HOME=HERE
from lights import load_lighting
from fit import install

limit=len(buf)
def camera94(yaw=0.,pitch=0.,pos=(0,1.11828511,2.23944615),fov=60.):
    y,p=np.radians([yaw,pitch])
    forward=np.array([np.sin(y)*np.cos(p),np.sin(p),np.cos(y)*np.cos(p)])
    right=np.array([np.cos(y),0,-np.sin(y)])
    up=np.cross(forward,right)
    scale=np.tan(np.radians(fov/2))
    basis=np.zeros((4,4),dtype='<f4')
    basis[:,:3]=[right*scale*16/9,up*scale,np.array(pos)*40+forward,forward]
    basis[2,3]=40
    return basis.tobytes()

class Renderer:
    gpu=None
    def open(self,large,scene):
        self.close()
        self.gpu=(Native103 if large==5 else Ultra96 if large==4 else Large96 if large else Preview96)()
        g=self.gpu
        g.__enter__()
        feed=Feed(src);feed.load(rows)
        g.commit(('offline',(1,1),rows),feed)
        self.switch(scene)
    def switch(self,name):
        assert name in ('station','hangar')
        profile=json.loads(Path(name+'-fill.json').read_text())['materials']
        valid_keys={(m['geometry_id'],m['mesh']) for m in report}
        assert all((m['geometry_id'],m['id']) in valid_keys for m in profile)
        buf[16384:20000]=bytes(3616)
        # The ring fit clipped all RGB channels at the optimizer limit.
        # Use the surrounding pedestal's irradiance, keeping the ring BRDF.
        materials={m['id']:m for m in profile}
        if name=='hangar' and materials[27]['lobes'][2]==[3.,3.,3.]:
            materials[27]['lobes']=materials[25]['lobes']
        install(buf,profile)
        del buf[limit:]
        load_lighting(name,buf)
        if self.gpu.binary=='neural.exe':
            atlas=Path('material150.bin')
            if atlas.stat().st_size!=64+3840*2160*16:raise ValueError('Materialdaten unvollstaendig')
            buf.extend(bytes(-len(buf)%16))
            struct.pack_into('<I',buf,4008,len(buf))
            buf.extend(atlas.read_bytes())
            import zlib
            for addr,filename in [(4004,'marks.z'),(4012,'trim.z')]:
                struct.pack_into('<I',buf,addr,len(buf))
                buf.extend(zlib.decompress(Path(filename).read_bytes()))
            assert len(buf)<480<<20
        self.gpu.vertices(buf,33)
        self.name=name
    def draw(self,cam,depth=4,denoise=True,history=True,effects=3,seed=0,illum=None):
        g=self.gpu
        g.depth=depth;g.filter_on=denoise;g.reproject=history;g.effects=effects;g.seed=seed
        return g.render(cam,illum if illum is not None else light,(1,1,2))
    def close(self):
        if self.gpu is not None:
            g,self.gpu=self.gpu,None
            if hasattr(g,'p') and not g.p.stdout.closed:g.__exit__()

if __name__=='__main__':
    renderer=Renderer()
    metrics={}
    try:
        for large in [False,True]:
            renderer.open(large,'station')
            g=renderer.gpu
            w=g.size[0]
            key=f'{w}-station'
            def render(**kw):return renderer.draw(camera94(),**kw)
            def rms(a,b):return float(np.sqrt(np.mean((np.asarray(a,float)-np.asarray(b,float))**2)))
            first=render(denoise=False)
            first.save(key+'-raw.png')
            for j in range(63):reference=render(denoise=False)
            assert g.samples==64
            filtered=render()
            filtered.save(key+'-filter.png')
            assert g.samples==1
            for j in range(31):still=render()
            still.save(key+'.png')
            assert g.samples==32
            rms1,rms2=rms(first,reference),rms(filtered,reference)
            m=[]
            for j in range(1,21):
                cam=camera94(j*.45,j*-.16,(j*.002,1.11828511,2.23944615))
                img=renderer.draw(cam)
                assert g.samples==1 and 0<g.reflected<=g.hits
                m.append(g.reflected/g.hits)
            img.save(key+'-move.png')
            assert np.mean(m)>.5
            back=renderer.draw(camera94(180))
            assert g.reflected==0
            renderer.draw(cam,history=False)
            fresh=renderer.draw(camera94(),history=False)
            assert g.reflected==0
            assert np.array_equal(fresh,filtered)
            render()
            render(effects=0)
            assert g.samples==1 and g.reflected==0
            renderer.switch('hangar')
            for j in range(32):hangar=render()
            hangar.save(f'{w}-hangar.png')
            assert g.samples==32 and not np.array_equal(still,hangar)
            metrics[w]=dict(rms_first=rms1,rms_filtered=rms2,rms32=rms(still,reference),reuse=float(np.mean(m)),gpu_ms=g.ms)
            print(metrics[w],flush=True)
    finally:renderer.close()
    Path('tests.json').write_text(json.dumps(metrics,indent=2))
