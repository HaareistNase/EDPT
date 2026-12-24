"""DXR foreground with depth-masked pre-HUD environment radiance."""
from pathlib import Path
import argparse, csv, json, struct, subprocess, time, collections
import numpy as np
from PIL import Image
from channels import hud_layer,unpack26
from wechsel import GAME,TEST,digest
ROOT=Path(__file__).resolve().parent
W,H=768,432

def inspect_frame(folder,out):
    seq,copies,ok,group=map(int,(folder/'status.txt').read_text().split())
    with (folder/'draws.csv').open() as f:
        rows=list(csv.DictReader(f))
    if not ok or seq!=len(rows): raise ValueError('Unvollstaendige Aufnahme')
    passes=[]
    seen=set()
    for r in rows:
        key=tuple(r[k] for k in ('rt0','rt1','rt2','rt3','depth','vpW','vpH'))
        if not passes or passes[-1]['targets']!=key:
            passes.append(dict(first=int(r['seq']),targets=key,draws=0,triangles=0,materials=0))
        p=passes[-1]
        p['draws']+=1
        p['materials']+=int(r['group']!='0')
        if r['topology']=='4':p['triangles']+=int(r['count'])//3*int(r['instances'])
        seen.add(tuple(r[k] for k in ('api','vb0','vb1','ib','stride0','stride1','off0','off1','io','ifmt','start','count','base','topology','layout')))
    summary=dict(draws=seq,api=dict(collections.Counter(r['api'] for r in rows)),geometry_ranges=len(seen),
                 shader_pairs=len({(r['vs'],r['ps']) for r in rows}),snapshots=copies,group=group,
                 material_draws=sum(int(r['group'])==group and group!=0 for r in rows),passes=passes)
    (out/'passes.json').write_text(json.dumps(summary,indent=2))
    print(seq,'Draws,',len(passes),'Zielwechsel,',summary['material_draws'],'Material-Draws')
    from catalog import catalog
    catalog(folder,out,rows,group)
    from localmesh import extract
    extract(folder,out,rows)
    if not copies:raise ValueError('Kein kompatibles MRT mit Tiefenpuffer. Siehe passes.json.')

def plane(path):
    w,h,fmt,pitch=struct.unpack('<4I',path.open('rb').read(16))
    if not (0<w<=4096 and 0<h<=4096 and 0<pitch<=131072 and path.stat().st_size==16+pitch*h):
        raise ValueError(path)
    a=np.memmap(path,dtype='u1',mode='r',offset=16,shape=(h,pitch))
    def take(dtype,channels):
        line=a[:,:w*channels*np.dtype(dtype).itemsize].view(dtype).reshape(h,w,channels)
        return line[np.minimum(h-1,((np.arange(H)+.5)*h/H).astype(int))[:,None],
                    np.minimum(w-1,((np.arange(W)+.5)*w/W).astype(int))[None,:]]
    if fmt in (40,20):return take('<f4',2 if fmt==20 else 1)[:,:,0]
    if fmt==45:return (take('<u4',1)[:,:,0]&0xffffff)/16777215.
    if fmt==55:return take('<u2',1)[:,:,0]/65535.
    if fmt==26:return take('<u4',1)[:,:,0]
    if fmt==24:
        x=take('<u4',1)
        return ((x>>np.array([0,10,20]))&1023)/1023.
    if fmt in (10,11):
        x=take('<f2' if fmt==10 else '<u2',4)[:,:,:3].astype('f')
        return x if fmt==10 else x/65535.
    if fmt not in (28,29,87,91):raise ValueError(f'{path.name} DXGI {fmt}')
    x=take('u1',4)[:,:,:3]/255.
    if fmt in (87,91):x=x[:,:,::-1]
    if fmt in (29,91):x=np.where(x<.04045,x/12.92,((x+.055)/1.055)**2.4)
    return x

def mesh(depth,fov,forward):
    d=1-depth if forward else depth
    # Keep remote sky samples out of the local BLAS. Their emission survives at z=0.
    valid=np.isfinite(d)&(d>=.025/100000)&(d<=1)
    print(int(np.count_nonzero((d>0)&(d<.025/100000))),"Fernpixel ausserhalb DXR-Reichweite")
    z=np.divide(.025,d,out=np.zeros_like(d),where=valid)
    y,x=np.indices((H,W))
    scale=2*np.tan(np.radians(fov/2))/H
    v=np.stack([(x+.5-W/2)*scale*z,(H/2-y-.5)*scale*z,z],axis=-1).astype('<f4')
    i=np.arange(W*H,dtype='<u4').reshape(H,W)[:-1,:-1].ravel()
    tri=np.concatenate([np.stack([i,i+1,i+W],1),np.stack([i+1,i+W+1,i+W],1)])
    tz=z.ravel()[tri]
    lo=tz.min(1)
    tri=tri[(lo>0)&(tz.max(1)<lo*1.08)]
    if not len(tri):raise ValueError('Keine zusammenhaengenden Tiefenwerte')
    print(len(tri),'Dreiecke aus sichtbaren Tiefenwerten')
    return struct.pack('<II',H*W,tri.size)+v.tobytes()+tri.tobytes()

def render(folder,out,fov,forward,world=True,ev=1.5,passes=4,interactive=False,native=False):
    out.mkdir(exist_ok=True,parents=True)
    inspect_frame(folder,out)
    maps=[]
    for i,name in enumerate(('roughness-normal','diffuse','specular')):
        x=plane(folder/f'{i}.raw')
        x=np.rint(np.clip(np.nan_to_num(x),0,1)*255).astype('u1')
        Image.fromarray(x).save(out/(name+'.png'))
        if i==0:
            packed=np.rint(np.clip(np.nan_to_num(plane(folder/'0.raw')),0,1)*1023).astype('<u4')
            maps.append(np.ascontiguousarray(packed[:,:,0]|(packed[:,:,1]<<10)|(packed[:,:,2]<<20)).view('u1').reshape(H,W,4))
            del packed
        else:maps.append(np.pad(x,((0,0),(0,0),(0,1))))
    em=plane(folder/'3.raw')
    if em.ndim!=2:
        if np.any(em):raise ValueError('Emission erwartet R11G11B10_FLOAT')
        em=np.zeros((H,W),'<u4')
    depth=plane(folder/'4.raw')
    has_sky=not forward and (folder/'sky.raw').exists()
    if native and not has_sky:raise RuntimeError('Kein HDR-Himmel erfasst. Vorschau ausgelassen.')
    if has_sky:
        sky=plane(folder/'sky.raw')
        if struct.unpack('<3I',(folder/'sky.raw').open('rb').read(12))[:2]!=struct.unpack('<2I',(folder/'4.raw').open('rb').read(8)):
            raise ValueError('HDR-Himmel und Tiefenpuffer haben verschiedene Aufloesungen')
        if sky.shape!=depth.shape or sky.dtype!=np.uint32:raise ValueError('HDR-Himmel inkompatibel')
        mask=(depth>=0)&(depth<2.5e-7)
        if np.any(sky[~mask]):raise ValueError('HDR-Himmel enthaelt Vordergrund')
        if native and mask.mean()>.015 and not np.any(sky[mask]):
            raise RuntimeError('Leerer Himmel trotz Fernsicht. Vorschau ausgelassen.')
        em=np.where(mask,sky,em)
        print('HDR-Himmel',int(mask.sum()),'Pixel, davon',int(np.count_nonzero(sky[mask])),'mit Strahlung')
        del sky,mask
    elif np.any(depth<2.5e-7):
        print('Altaufnahme ohne HDR-Himmel')
    maps.append(np.ascontiguousarray(em).view('u1').reshape(H,W,4))
    attrs=np.stack(maps,2).tobytes()
    del maps,x
    from placement import build
    extra=build(folder,out) if not forward and fov is None else None
    from lights122 import lights
    angle=extra[0] if extra else (fov or 61.5)
    attrs+=lights(plane(folder/'3.raw') if has_sky else em,1-depth if forward else depth,angle,ev)
    from channels import instruments
    hud=hud_layer(folder,out,W,H)
    attrs+=instruments(hud,1-depth if forward else depth,angle)
    from probes import probes
    attrs+=probes(folder,1-depth if forward else depth,attrs,angle)
    geo=mesh(depth,angle,forward)
    assets=[geo]
    if world and extra:assets.append(extra[1])
    packet=struct.pack('<II',len(assets),len(assets))+b''.join(struct.pack('<I',len(b))+b for b in assets)
    packet+=np.arange(len(assets),dtype='<u4').tobytes()+struct.pack('<II',0xffffffff,len(attrs))+attrs
    exe=ROOT/{768:'scene.exe',1536:'scene2.exe',3840:'scene5.exe'}[W]
    with subprocess.Popen([str(exe)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,cwd=ROOT) as proc:
        def send(data):
            proc.stdin.write(data)
            proc.stdin.flush()
        send(packet)
        del packet,geo,assets,attrs
        head=proc.stdout.read(24)
        if head[:4]!=b'RDY1' or head[20:]!=b'VTX1':raise RuntimeError('DXR Upload')

        fill=not (folder/"energy0.diff").exists()
        air=not fill and np.mean((depth>.025/1800)&(depth<.025/20))>.05
        from sun import solar
        daylight,star,tangent=solar(folder,1-depth if forward else depth,angle)
        def step(index,offset=0,x=-.6,y=.8,mesh=1,bounce=True,spill=True,lighting=True,points=True,spots=True,worklight=fill,atmosphere=air,sun=daylight,hdr=False):
            send(struct.pack('<I23f20x',0,index,offset,x,y,mesh,bounce,spill,lighting,points,spots,worklight,atmosphere,hdr,sun,*star,np.tan(np.radians(angle/2)),has_sky,tangent))
            b=proc.stdout.read(W*H*4+12)
            if len(b)!=W*H*4+12:
                raise RuntimeError(f'DXR abgebrochen, Durchlauf {index+1}, {W}x{H}, Worker {proc.poll()}. Siehe HRESULT oben.')
            if hdr:return b[:-12]
            return Image.frombytes('RGBA',(W,H),b[:-12]),struct.unpack('<dI',b[-12:])[0]
        from channels import hud_transfer,preview_hud
        transfer=hud_transfer(folder,W,H) if hud is not None and not native else None
        def display(im,offset=0):
            return preview_hud(im,transfer,ev+offset)
        if interactive:
            from studio import run
            run(step,display,out,passes,ev,bool(world and extra),fill,air,daylight)
        else:
            for i in range(passes):
                im,ms=step(i)
                print('DXR',i+1,round(ms,2),'ms',out)
            im.save(out/'dxr.png')
            if native:
                hdr=step(passes,hdr=True)
            else:display(im).save(out/'display.png')
        proc.stdin.close()
    if native:
        from native import publish
        publish(folder,out,hdr)

if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('folder',type=Path,nargs='?')
    ap.add_argument('--forward',action='store_true')
    ap.add_argument('--fov',type=float,default=None)
    ap.add_argument('--wait',action='store_true')
    ap.add_argument('--large',action='store_true')
    ap.add_argument('--show',action='store_true')
    ap.add_argument('--uhd',action='store_true')
    ap.add_argument('--depth-only',action='store_true')
    ap.add_argument('--ev',type=float,default=1.5)
    ap.add_argument('--interactive',action='store_true')
    ap.add_argument('--passes',type=int,default=4,choices=range(1,129),metavar='1..128')
    ap.add_argument('--native',action='store_true')
    a=ap.parse_args()
    if a.native and (a.interactive or not a.uhd or not a.wait or a.folder):ap.error('--native erfordert --wait --uhd ohne Ordner')
    if not -6<=a.ev<=6:ap.error('EV')
    if a.uhd:W,H=3840,2160
    elif a.large:W,H=1536,864
    if a.fov is not None and not 1<a.fov<179:ap.error('FOV')
    folder=a.folder
    if not folder:
        def files():
            roots=['edpt-full-v140'] if a.wait else ['edpt-full-v121','edpt-full-v140']
            return {p for name in roots for p in (GAME/name).glob('*/status.txt')}
        if not a.wait and not files():
            folder=max((GAME/'edpt-full-v120').glob('*/status.txt'),key=lambda f:f.stat().st_mtime_ns).parent
        old=files() if a.wait else set()
        if a.wait:
            import ctypes as ct
            if digest(GAME/'dxgi.dll')!=TEST:raise SystemExit('Bei beendetem Spiel HimmelTestAktivieren.cmd starten.')
            kernel=ct.WinDLL('kernel32',use_last_error=True)
            kernel.OpenEventW.argtypes=[ct.c_uint,ct.c_int,ct.c_wchar_p]
            kernel.OpenEventW.restype=ct.c_void_p
            kernel.SetEvent.argtypes=[ct.c_void_p]
            kernel.CloseHandle.argtypes=[ct.c_void_p]
            handle=kernel.OpenEventW(2,0,r'Local\EDPT140.OneFrame')
            if not handle:raise SystemExit('Kein aktiver V14-Renderer. Elite mit V14 starten und im Cockpit warten.')
            try:
                print('Jetzt zu Elite wechseln. Aufnahme in 8 Sekunden im aktiven Spielfenster.')
                time.sleep(8)
                if not kernel.SetEvent(handle):raise ct.WinError(ct.get_last_error())
            finally:kernel.CloseHandle(handle)
            deadline=time.monotonic()+90
        while not folder and not (fresh:=files()-old):
            if not a.wait:raise SystemExit('Keine Aufnahme')
            if time.monotonic()>deadline:raise SystemExit('Keine Aufnahme nach 90 s. Spielfenster aktiv?')
            time.sleep(.5)
        if not folder:folder=max(fresh,key=lambda p:p.stat().st_mtime_ns).parent
        time.sleep(.3)
    dest=ROOT/'results'/folder.name
    if a.uhd:dest=dest/'uhd'
    elif a.large:dest=dest/'large'
    if a.depth_only:dest=dest/'control'
    render(folder,dest,a.fov,a.forward,not a.depth_only,a.ev,a.passes,a.interactive,a.native)
    if (a.wait or a.show) and not a.interactive and not a.native:
        from viewer import show
        show(dest/'display.png' if (dest/'display.png').exists() else dest/'dxr.png')
