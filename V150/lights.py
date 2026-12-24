from fit import *
def sources(root,report):
    clusters=[]
    for side in (-1,1):
        for label,anchor,offset,ids,power,radius,soft in [
          ('switch',(.65,.45,4.2),(0,.035,0),(6,7,8),(.0024,.00145,.0008),.48,.055),
          ('side',(1,.3,3.9),(-.035,0,0),(6,7,8),(.002,.00085,.00065),.42,.05),
          ('roof',(.9,1.9,3.75),(0,-.055,0),(33,),(.092,.086,.078),2.6,.15)]:
            parts=[]
            for rid in ids:
                key=next(m['geometry_id'] for m in report if m['mesh']==rid)
                raw=(root/'GeometryCache'/(key+'.mesh')).read_bytes()
                assert hashlib.sha256(raw).hexdigest()==key
                v=np.frombuffer(raw,'<f4',struct.unpack_from('<I',raw)[0]*3,8).reshape(-1,3)
                pts=v[np.linalg.norm(v-np.array(anchor)*[side,1,1],axis=1)<.16]
                assert len(pts)>0
                parts.append(pts)
            pos=np.concatenate(parts).mean(0)+np.array(offset)*[side,1,1]
            clusters.append(dict(label=label,meshes=ids,position=pos.tolist(),power=power,radius=radius,soft=soft))
    return clusters

def create(name,ids,root,report):
    meta=json.loads(Path(name+'.json').read_text())
    for i in meta['train']:
        assert hashlib.sha256(path(i).read_bytes()).hexdigest()==meta['sha256'][str(i)]
    frame=np.median([reference(i,(768,432)) for i in meta['train']],0)
    # Keep only rays leaving the ship. Reject colored HUD lines and silhouettes.
    sky=ids==0
    for axis in (0,1):
        for d in (-3,3):sky&=np.roll(ids,d,axis)==0
    sky&=~((frame[:,:,0]>80)&(frame[:,:,0]>2.5*frame[:,:,2])&(frame[:,:,1]<.65*frame[:,:,0]))
    rgb=np.minimum(inverse(frame),6)
    avg=rgb[sky].mean(0)
    levels={}
    for i,s in enumerate([8,16,24,48]):
        def block(x):return x.reshape(432//s,s,768//s,s,-1).sum((1,3))
        count=block(sky.astype(float))
        levels[str(i)]=((block(rgb*sky[:,:,None])+avg*2)/(count+2)).astype('<f4')
    np.savez(name+'-probe.npz',**levels)
    lamps=sources(root,report)
    for lamp in lamps:
        if lamp['label']=='roof' and name=='station':lamp['power']=[.135,.162,.2]
    if name=='station':
        for side in (-1,1):
            lamps.append(dict(label='bay',meshes=[],position=[side*2.75,1.45,5.25],power=[.52,.68,.85],radius=3.1,soft=.28))
    Path(name+'-lights.json').write_text(json.dumps(dict(average=avg.tolist(),sources=lamps,skyPixels=int(sky.sum()),frames=meta['train'],localGain=.65,envGain=.75),indent=2))

def load_lighting(name,buf):
    cfg=json.loads(Path(name+'-lights.json').read_text())
    lamps=list(cfg['sources'])
    # Shader slots 6/7 fade with the bay. Keep instruments at 8..10.
    labels=['switch','side','roof']*2
    if [m['label'] for m in lamps] not in (labels,labels+['bay','bay']):
        raise ValueError(f'Unexpected lamp layout for {name}')
    if len(lamps)==6:
        lamps.extend(dict(label='bay',position=(0,0,0),radius=0,
                          power=(0,0,0),soft=0) for _ in range(2))
    # Soft instrument proxies in ship space, evaluated on primary and bounce hits.
    for x,y,z,power in [(-.65,.73,4.36,.040),(.65,.73,4.36,.040),(0,.57,4.0,.052)]:
        lamps.append(dict(label='instrument',position=(x,y,z),radius=.88,
                          power=(power,power*.245,power*.038),soft=.16))
    assert 0<len(lamps)<=16
    struct.pack_into('<I3f',buf,20000,len(lamps),*np.multiply(cfg['average'],cfg['envGain']))
    for i,m in enumerate(lamps):
        struct.pack_into('<f',buf,20600+i*4,float(m['label']=='roof'))
        struct.pack_into('<8f',buf,20064+i*32,*m['position'],m['radius'],*np.multiply(m['power'],cfg['localGain']),m['soft'])
    with np.load(name+'-probe.npz') as data:
        for i in range(4):
            a=data[str(i)]*np.float32(cfg['envGain'])
            assert a.shape[2]==3 and np.isfinite(a).all() and a.min()>=0
            struct.pack_into('<3I',buf,20016+12*i,len(buf),a.shape[1],a.shape[0])
            buf.extend(a.astype('<f4').tobytes())
    assert len(buf)<256<<20

