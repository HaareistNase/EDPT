import numpy as np
def unpack26(raw):
    def f(m,w):
        return (((m&((1<<(w+5))-1))<<(10-w)).astype('<u2')).view('<f2').astype('f')
    return np.nan_to_num(np.stack([f(raw,6),f(raw>>11,6),f(raw>>22,5)],-1),nan=0,posinf=0)

def decode(x,fmt):
    if fmt==26:return unpack26(x)
    if fmt==24:return ((x[...,None]>>np.array([0,10,20]))&1023).astype('f')/1023
    if fmt in (10,11):return x[...,:3].astype('f')/(65535 if fmt==11 else 1)
    v=x[...,:3].astype('f')/255
    if fmt in (87,91):v=v[...,::-1]
    if fmt in (29,91):v=np.where(v<.04045,v/12.92,((v+.055)/1.055)**2.4)
    return v
import struct
from PIL import Image
def hud_transfer(folder,W,H):
    """Estimate per-pixel transmission and emitted light in draw order."""
    def first_draw(path):
        with path.open('rb') as f:return struct.unpack('<6I',f.read(24))[4]
    files=sorted([*folder.glob('hud*.delta'),*folder.glob('holo*.delta')],key=first_draw)
    if not files:return None
    size=None
    for path in files:
        with path.open('rb') as f:w,h,fmt,stride,_,_=struct.unpack('<6I',f.read(24))
        if not (0<w<=4096 and 0<h<=4096 and stride in (4,8)):raise ValueError(path)
        if size is None:
            size=w,h
            transfer=np.zeros((h*w,4),'f')
            transfer[:,3]=1
        if size!=(w,h):raise ValueError('HUD resolution changed')
        typ={10:('<f2',4),11:('<u2',4),26:'<u4',24:'<u4'}.get(fmt,('u1',4))
        dt=np.dtype([('pos','<u4'),('before',typ),('after',typ)])
        if dt.itemsize!=4+stride*2 or (path.stat().st_size-24)%dt.itemsize:raise ValueError(path)
        with path.open('rb') as f:
            f.seek(24)
            while True:
                data=np.fromfile(f,dtype=dt,count=262144)
                if not len(data):break
                ids=data['pos']
                if ids.max()>=w*h:raise ValueError(path)
                src=decode(data['before'],fmt)
                dst=decode(data['after'],fmt)
                # Largest scalar transmission consistent with nonnegative emission.
                ratio=np.divide(dst,src,out=np.ones_like(src),where=src>0)
                t=np.clip(ratio.min(1),0,1)[:,None]
                layer=transfer[ids]*t
                layer[:,:3]+=np.maximum(0,dst-src*t)
                transfer[ids]=layer
    transfer=transfer.reshape(h,w,4)
    if size!=(W,H):
        transfer=np.stack([np.asarray(Image.fromarray(transfer[:,:,j]).resize(
            (W,H),Image.Resampling.BOX)) for j in range(4)],2)
    return transfer

def preview_hud(im,transfer,ev):
    if transfer is None:return im.convert('RGB')
    result=np.array(im.convert('RGB'))
    # Operate in linear display light. Only the DXR surface supplies background.
    lut=(np.arange(256,dtype='f')/255)**2.2
    for y in range(0,len(result),128):
        tile=result[y:y+128]
        layer=transfer[y:y+128]
        light=lut[tile]*layer[:,:,3:]+layer[:,:,:3]*2**ev
        tile[:]=np.rint(255*np.clip(light,0,1)**(1/2.2))
    return Image.fromarray(result)

def hud_layer(folder,out,W,H):
    dst=None
    for path in sorted(folder.glob('hud*.delta'))+sorted(folder.glob('holo*.delta')):
        with path.open('rb') as f:
            w,h,fmt,size,first,last=struct.unpack('<6I',f.read(24))
        if not (0<w<=4096 and 0<h<=4096 and size in (4,8)):raise ValueError(path)
        typ={10:('<f2',4),11:('<u2',4),26:'<u4',24:'<u4'}.get(fmt,('u1',4))
        dt=np.dtype([('pos','<u4'),('before',typ),('after',typ)])
        if dt.itemsize!=4+size*2 or (path.stat().st_size-24)%dt.itemsize:raise ValueError(path)
        data=np.fromfile(path,dtype=dt,offset=24)
        if not len(data):continue
        pos=data['pos']
        if pos.max()>=w*h:raise ValueError(path)
        if dst is None:
            dst=np.zeros((H*W,3),'f')
            holo=np.zeros_like(dst)
        delta=np.nan_to_num(decode(data['after'],fmt)-decode(data['before'],fmt),nan=0,posinf=0,neginf=0)
        target=holo if path.stem.startswith('holo') else dst
        if (w,h)==(W,H):target[pos]+=delta
        else:
            ids=((pos//w)*H//h)*W+(pos%w)*W//w
            np.add.at(target,ids,delta*(W*H/(w*h)))
        print(path.stem,first,last,len(data),'Pixel')
    if dst is None:return None
    h=np.maximum(holo.reshape(H,W,3),0)
    d=np.maximum(dst.reshape(H,W,3),0)
    # Binary coverage for luminous strokes. Keep broad low-intensity optical effects separate.
    peak=d.max(2)
    # Local contrast separates fine instrument strokes from the broad optical pass.
    from PIL import ImageFilter
    level=Image.fromarray(np.uint8(255*np.minimum(peak*6,1)**.45))
    smooth=np.asarray(level.filter(ImageFilter.BoxBlur(max(2,W/320))),dtype='f')
    mask=(np.asarray(level,dtype='f')>smooth+9)&(peak>.004)
    mask|=peak>.075
    hm=h.max(2)>.0005
    mask |= hm
    d+=h
    color=np.rint(255*np.clip(d*9,0,1)**(1/2.2)).astype('u1')
    color[~mask]=0
    Image.fromarray(color).save(out/'hud.png')
    Image.fromarray(np.uint8(255*np.clip(h*9,0,1)**.45)).save(out/'hologram.png')
    print("HUD deckend",mask.sum(),"Hologramm",hm.sum())
    return color,mask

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
