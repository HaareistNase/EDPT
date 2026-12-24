"""Native D3D11 preview handoff. No screenshot is used as input."""
import csv, ctypes as ct, mmap, struct, time
import numpy as np
from PIL import Image

SIZE=3840*2160*4
def signature(folder):
    with (folder/'draws.csv').open() as f:
        rows={int(r['seq']):r for r in csv.DictReader(f)}
    seq=[]
    for path in folder.glob('hud*.delta'):
        with path.open('rb') as f:w,h,fmt,size,first,last=struct.unpack('<6I',f.read(24))
        if (w,h,fmt,size)==(3840,2160,26,4):seq.append(first)
    if not seq:raise ValueError('Kein 4K HDR Cockpit-HUD in der Aufnahme')
    hud=rows[min(seq)]
    for p in sorted(folder.glob('light-*-vs-b2-*.bin'),key=lambda p:int(p.stem.split('-')[1])):
        _,idx,_,_,offset,_=p.stem.split('-')
        if int(offset) or p.stat().st_size!=784:continue
        camera=np.fromfile(p,'<f4').reshape(-1,4)[[2,3,4,5,10,11,12,13]]
        if not np.isfinite(camera).all() or not np.isclose(camera[6,3],.025):continue
        return int(hud['vs']),int(hud['ps']),int(rows[int(idx)]['ps']),camera.tobytes()
    raise ValueError('Keine passende Kamera im Lichtpass')

def publish(folder,out,hdr):
    if len(hdr)!=SIZE:raise ValueError('Vorschau erfordert UHD')
    pid=int(folder.name.split('_')[0])
    vs,ps,light,camera=signature(folder)
    kernel=ct.WinDLL('kernel32',use_last_error=True)
    kernel.OpenEventW.argtypes=[ct.c_uint,ct.c_int,ct.c_wchar_p]
    kernel.OpenEventW.restype=ct.c_void_p
    kernel.SetEvent.argtypes=[ct.c_void_p]
    kernel.CloseHandle.argtypes=[ct.c_void_p]
    event=kernel.OpenEventW(2,0,r'Local\EDPT144.Show')
    if not event:raise SystemExit('V14.4 nicht aktiv. Spiel mit V14.4 starten.')
    try:
        with mmap.mmap(-1,256+2*SIZE,tagname=fr'Local\EDPT144.Frame.{pid}') as mem:
            if struct.unpack_from('<I',mem,16)[0]:raise RuntimeError('Vorschau bereits aktiv')
            mem[256:256+SIZE]=hdr
            struct.pack_into('<8I3Q128sII',mem,0,0x144ed001,3840,2160,pid,1,0,0,0,vs,ps,light,camera,0,0)
            try:
                if not kernel.SetEvent(event):raise ct.WinError(ct.get_last_error())
                print('Vorschau angefordert. Elite im Vordergrund lassen. ESC beendet die Vorschau.')
                deadline=time.monotonic()+18
                saved=False
                while time.monotonic()<deadline:
                    running,frames,mismatch,fmt=struct.unpack_from('<4I',mem,16)
                    screen,draws=struct.unpack_from('<2I',mem,184)
                    if screen and not saved:
                        pixels=mem[256+SIZE:256+2*SIZE]
                        if screen==24:
                            data=np.frombuffer(pixels,'<u4')
                            im=Image.merge('RGB',[Image.frombytes('L',(3840,2160),(((data>>n)&1023)>>2).astype('u1').tobytes()) for n in (0,10,20)])
                        elif screen in (28,29,87,91):
                            im=Image.frombytes('RGB',(3840,2160),pixels,'raw','BGRX' if screen in (87,91) else 'RGBX')
                        else:raise ValueError(screen)
                        im.save(out/'native.png')
                        saved=True
                    if not running:break
                    time.sleep(.1)
                result=f'Frames {frames}, HUD-Draws {draws}, Kamera verworfen {mismatch}, RT {fmt}, Backbuffer {screen}'
                (out/'native.txt').write_text(result)
                print(result)
                if not frames:raise SystemExit('Kein passender Frame. Kamera im Cockpit ruhig halten und erneut aufnehmen.')
                if saved:print(out/'native.png')
            finally:struct.pack_into('<I',mem,16,0)
    finally:kernel.CloseHandle(event)
