import hashlib,json,struct,re
from PIL import Image

def require(ok):
    if not ok:raise ValueError('material contract')

def unique(items):
    require(len(dict(items))==len(items))
    return dict(items)

def stamp(p):
    require(p.resolve(strict=True)==p.absolute())
    s=p.stat()
    return s.st_ino,s.st_size,s.st_mtime_ns

def texture(p,key,srgb,budget):
    info=stamp(p)
    require(148<=info[1]<=32<<20)
    with p.open('rb') as f:b=f.read(info[1]+1)
    require(len(b)==info[1] and hashlib.sha256(b).hexdigest()==key)
    require(b[:8]==b'DDS |\0\0\0' and b[84:88]==b'DX10')
    h,w,size,depth,mips=struct.unpack_from('<5I',b,12)
    fmt,dim,misc,array,alpha=struct.unpack_from('<5I',b,128)
    require(0<w<=4096 and 0<h<=4096 and w*h*4<=budget)
    require((dim,misc,array,mips,depth)==(3,0,1,1,0) and fmt in (28,72,99) and srgb==(fmt!=28))
    length=w*h*4 if fmt==28 else ((w+3)//4)*((h+3)//4)*(8 if fmt==72 else 16)
    require(len(b)==148+length)
    if fmt==28:return w,h,b[148:]
    code=1 if fmt==72 else 7
    return w,h,Image.frombytes('RGBA',(w,h),b[148:],'bcn',(code,'BC'+str(code))).tobytes()

def binding(root,m,e,d):
    mid=e['material_id']
    mat=m['materials'][mid]
    require(e['decoded_id']==d and hashlib.sha256(json.dumps(mat,sort_keys=True).encode()).hexdigest()==mid)
    factor=mat['base_color']
    require(mat['alpha_mode']=='opaque' and len(factor)==3 and all(type(x) in (float,int) and 0<=x<=1 for x in factor))
    if not mat['maps']:return factor,None
    a=mat['maps']['base_color']
    key=a['texture_id']
    require(re.fullmatch('[0-9a-f]{64}',key) and a['file']==key+'.dds')
    require(type(a['uv'])==int and 0<=a['uv']<=2 and type(a['srgb'])==bool and a['channels']=='rgb')
    p=root/'TextureCache'/a['file']
    return factor,(p,key,a['uv'],a['srgb'],stamp(p))

def plan(root,rows,files):
    path=root/'EDPT.Materials.V1.json'
    info=stamp(path)
    require(info[1]<=4<<20)
    with path.open('rb') as f:m=json.loads(f.read(info[1]+1),object_pairs_hook=unique)
    require(stamp(path)==info and m['schema']=='edpt.materials.v1' and m['preview_only'] is True and m['renderer_ready'] is True)
    index={}
    for e in m['meshes']:
        k=e['geometry_id']
        index[k]=None if k in index else e
    result={}
    for _,(k,n,t) in rows:
        try:result[k]=binding(root,m,index[k],files[k][2][0][1])
        except (ValueError,KeyError,TypeError,OSError,RuntimeError):continue
    return result

def pack(buf,rows,offsets,bindings,limit):
    cache={}
    maps=constants=0
    for i,(_, (k,n,t)) in enumerate(rows):
        if k not in offsets or k not in bindings:continue
        factor,a=bindings[k]
        off=w=h=uv=srgb=0
        if a:
            p,key,uv,srgb,info=a
            try:
                if (key,srgb) not in cache:
                    w,h,data=texture(p,key,srgb,limit-len(buf))
                    require(stamp(p)==info)
                    cache[key,srgb]=(len(buf),w,h)
                    buf.extend(data)
                off,w,h=cache[key,srgb]
                maps+=1
            except (ValueError,OSError,RuntimeError,OverflowError):continue
        else:constants+=1
        struct.pack_into('<4I3fI',buf,4096+32*i,off,w,h,uv,*factor,1+int(srgb))
    print('V528 mapped',maps,'constants',constants,'textures',len(cache),'fallback',len(rows)-maps,flush=True)
    return maps

