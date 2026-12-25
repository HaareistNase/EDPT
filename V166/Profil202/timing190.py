"""V190. Windows QPC timestamps from consecutive requests on the render thread."""
import ctypes as ct
from statistics import median
import struct
import csv
from pathlib import Path

def read_clock(fn):
    t=ct.c_longlong()
    if not fn(ct.byref(t)):raise ct.WinError()
    return t.value

def now():
    return read_clock(ct.windll.kernel32.QueryPerformanceCounter)

# Mutually exclusive CPU intervals. Waitable is part of the tail, reported separately.
PHASES={'Antwort':(20,2),'RueckgabeCPU':(2,3),'VorHUD':(3,4),'Composite':(4,5),
        'BisPresent':(5,6),'Present':(6,7),'NachPresent':(7,8),'BisCapture':(8,9),
        'PackCPU':(9,10),'TinyMap':(11,12),'SurfaceMap':(13,14),'MemCopy':(15,16),
        'Lichtdaten':(17,18),'HUDDaten':(18,19),'Signal':(19,20)}

def measure(q,done,received,freq):
    # The first interval begins at the preceding signal, not the current one.
    if not (0<q[24]<=done<=received and q[24]<=q[20]<=received):return {}
    scale=1000/freq
    row={'Pause':(received-done)*scale,'Presents':q[23]}
    used=0
    for name,(i,j) in PHASES.items():
        if q[23]!=1 and name in ('BisPresent','Present','NachPresent','BisCapture'):continue
        start=q[24] if name=='Antwort' else q[i]
        end=q[j]
        if not (q[24]<=start<=end<=q[20]):continue
        row[name]=(end-start)*scale
        part=max(0,end-max(done,start))
        row['Pause_'+name]=part*scale
        used+=part
    if q[7] and q[7]<=q[21]<=q[22]<=q[8]:
        row['Waitable_in_NachPresent']=(q[22]-q[21])*scale
    row['Ankunft']=(received-q[20])*scale
    row['Pause_Ankunft']=(received-max(done,q[20]))*scale
    used+=received-max(done,q[20])
    if used>received-done:return {}
    row['Pause_Rest']=(received-done-used)*scale
    return row

class Timing:
    def __init__(self,test):
        self.freq=read_clock(ct.windll.kernel32.QueryPerformanceFrequency)
        self.path=Path('Test202.csv' if test else 'Timing202.csv')
        self.rows=[]
        self.last=None
        self.matches=0
        self.seen=False
        self.failed=False

    def request(self,mem,token,received):
        q=struct.unpack_from('<25Q',mem)
        if q[1]!=int.from_bytes(token,'little'):
            self.seen=False
            return
        self.seen=True
        if not self.last or q[0]!=self.last[0]:return
        _,done,worker=self.last
        if received-done>self.freq//4:return
        row=measure(q,done,received,self.freq)
        if row:
            self.rows.append(dict(Token=q[0],Next=q[1],Worker=worker,**row))
            self.matches+=1

    def finish(self,token,worker):
        self.last=(int.from_bytes(token,'little'),now(),worker)

    def report(self):
        rows,self.rows=self.rows,[]
        if not rows:return ' | DLL200 '+('wartet' if self.seen else 'keine Messdaten')
        if not self.failed:
            try:
                fields=['Token','Next','Worker','Pause','Presents',*PHASES,'Ankunft','Waitable_in_NachPresent',
                        *('Pause_'+k for k in PHASES),'Pause_Ankunft','Pause_Rest']
                with self.path.open('a',newline='') as f:
                    writer=csv.DictWriter(f,fieldnames=fields)
                    if not f.tell():writer.writeheader()
                    writer.writerows({k:round(v,5) if isinstance(v,float) else v for k,v in r.items()} for r in rows)
            except OSError as err:
                self.failed=True
                print('Timing190 CSV',err,flush=True)
        def fmt(k):
            values=[r[k] for r in rows if k in r]
            return f'{median(values):.2f}' if values else '-'
        return f' | DLL200 n={len(rows)} Median ms '+ ' '.join(k+'='+fmt(k) for k in (
            'TinyMap','SurfaceMap','MemCopy','Present','Waitable_in_NachPresent','Pause','Pause_Present',
            'Pause_BisCapture','Pause_TinyMap','Pause_SurfaceMap','Pause_MemCopy','Pause_Rest'))
