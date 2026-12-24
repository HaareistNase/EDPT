"""Single GUI-thread ownership. Immutable top-down DIB, no text/erase path."""
import ctypes as c, ctypes.wintypes as w, os, math
from PIL import Image
from types import SimpleNamespace
U=c.WinDLL('user32',use_last_error=True)
G=c.WinDLL('gdi32',use_last_error=True)
H=c.c_void_p
I=c.c_int
P=c.c_ssize_t
proc=c.WINFUNCTYPE(P,H,w.UINT,w.WPARAM,w.LPARAM)
class WC(c.Structure):
    _fields_=[('style',w.UINT),('callback',proc),('a',I),('b',I),('instance',H),('icon',H),('cursor',H),('brush',H),('menu',w.LPCWSTR),('name',w.LPCWSTR)]
class PS(c.Structure):
    _fields_=[('dc',H),('erase',I),('rect',w.RECT),('restore',I),('update',I),('reserved',c.c_byte*32)]
def api(lib,name,ret,*args):
    f=getattr(lib,name);f.restype=ret;f.argtypes=args
    return f
default=api(U,'DefWindowProcW',P,H,w.UINT,w.WPARAM,w.LPARAM)
begin=api(U,'BeginPaint',H,H,H)
end=api(U,'EndPaint',I,H,H)
draw=api(G,'StretchDIBits',I,H,*([I]*8),H,H,w.UINT,w.DWORD)
pixel=api(G,'GetPixel',w.DWORD,H,I,I)
invalidate=api(U,'InvalidateRect',I,H,H,I)
update=api(U,'UpdateWindow',I,H)
show=api(U,'ShowWindow',I,H,I)
destroy=api(U,'DestroyWindow',I,H)
client=api(U,'GetClientRect',I,H,H)
visible=api(U,'IsWindowVisible',I,H)
iconic=api(U,'IsIconic',I,H)
create=api(U,'CreateWindowExW',H,w.DWORD,w.LPCWSTR,w.LPCWSTR,w.DWORD,I,I,I,I,H,H,H,H)
import struct
def prepare(s):
    if s.image.size not in ((768,432),(1536,864)) or s.image.mode!='RGB' or not .1<s.cam.aspect<10:raise ValueError('invalid frame format')
    bits=s.image.tobytes('raw','BGRX')
    if len(bits)!=s.image.width*s.image.height*4:raise ValueError('short DIB')
    return SimpleNamespace(size=s.image.size,bits=bits,aspect=float(s.cam.aspect),crc=s.crc,lighting=s.lighting,frame=s.cam.info["frame"])

class Preview:
    def __init__(self,test=False,scale=1):
        self.front=None
        self.pending=None
        self.closed=False
        self.paints=self.erases=0
        self.test=test
        self.error=None
        self.callback=proc(self.window)
        self.name='DOTRetained'+str(os.getpid())
        self.instance=api(c.windll.kernel32,'GetModuleHandleW',H,H)(None)
        wc=WC(3,self.callback,0,0,self.instance,None,api(U,'LoadCursorW',H,H,H)(None,32512),None,None,self.name)
        if not U.RegisterClassW(c.byref(wc)):raise c.WinError(c.get_last_error())
        x,y=(4405,1380) if U.MonitorFromPoint(w.POINT(4800,1620),0) else (50,60)
        if scale==2 and x==4405:x,y=4024,1168
        self.h=create(0x08000000,self.name,'DOT DIAG | DXR'+(' | SIM' if test else ''),0xcf0000,x,y,1552 if scale==2 else 790,903 if scale==2 else 480,None,None,self.instance,None)
        if not self.h:raise c.WinError(c.get_last_error())
    def blit(self,dc,h,frame):
        r=w.RECT()
        if not client(h,c.byref(r)) or not r.right or not r.bottom:return False
        width,height=r.right,r.bottom
        # Fit inside the client. Composite bars into the same candidate, never clear the DC.
        a=frame.aspect
        key=(width,height)
        if getattr(frame,'key',None)!=key:
            # Fit in client pixels; padding and picture are one opaque DIB.
            sw,sh=width,height
            if width*height>40000000:raise ValueError('client size')
            iw=max(1,min(width,round(height*a)))
            ih=max(1,min(height,round(width/a)))
            left,top=(width-iw)//2,(height-ih)//2
            source=Image.frombytes('RGB',frame.size,frame.bits,'raw','BGRX')
            scaled=source if source.size==(iw,ih) else source.resize((iw,ih),Image.Resampling.BILINEAR)
            if (iw,ih)!=(width,height):
                canvas=Image.new('RGB',(width,height),(30,30,30))
                canvas.paste(scaled,(left,top))
                scaled=canvas
            frame.content=(left,top,iw,ih)
            data=scaled.tobytes('raw','BGRX')
            header=struct.pack('<IiiHHIIiiII',40,sw,-sh,1,32,0,len(data),0,0,0,0)
            frame.cache=(sw,sh,data,header)
            frame.key=key
        sw,sh,data,header=frame.cache
        ok=draw(dc,0,0,width,height,0,0,sw,sh,data,header,0,0xcc0020)>0
        if ok and self.test:
            self.samples=tuple(pixel(dc,width*i//16,height*j//12) for j in range(1,12) for i in range(1,16))
        return ok
    def window(self,h,msg,wp,lp):
        if msg==20:
            self.erases+=1
            return 1
        if msg==15:
            ps=PS()
            dc=begin(h,c.byref(ps))
            try:
                target=self.pending or self.front
                if dc and target and not iconic(h):
                    try:
                        if not self.blit(dc,h,target):raise OSError('GDI blit')
                        self.front=target
                        self.pending=None
                        self.paints+=1
                        self.error=None
                    except Exception as e:
                        self.error=str(e)
                        self.pending=None
                        if self.front and self.front is not target:self.blit(dc,h,self.front)
            finally:end(h,c.byref(ps))
            return 0
        if msg==5:
            if wp!=1:invalidate(h,None,False)
            return 0
        if msg==2:self.closed=True;return 0
        return default(h,msg,wp,lp)
    def repaint(self,erase=False):
        invalidate(self.h,None,erase)
        update(self.h)
    def offer(self,s):
        candidate=prepare(s)
        self.pending=candidate
        if not visible(self.h):show(self.h,4)
        self.repaint()
        if self.error and self.front is not candidate:raise OSError(self.error)
    def pump(self):
        msg=w.MSG()
        while U.PeekMessageW(c.byref(msg),None,0,0,1):
            U.TranslateMessage(c.byref(msg))
            U.DispatchMessageW(c.byref(msg))
        return not self.closed
    def close(self):
        if not self.closed:destroy(self.h)
        api(U,'UnregisterClassW',I,w.LPCWSTR,H)(self.name,self.instance)
