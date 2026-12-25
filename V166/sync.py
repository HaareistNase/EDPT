import os,argparse,ctypes as ct,ctypes.wintypes as wt,mmap,struct,time,math,sys
from pathlib import Path
import numpy as np
import timing190
import lights166
import run,receiver as rx
from sunshine import Lighting,local
K=ct.WinDLL('kernel32',use_last_error=True)
def bind(name,out,*args):
 f=getattr(K,name);f.restype=out;f.argtypes=args;return f
event=bind('CreateEventW',wt.HANDLE,ct.c_void_p,wt.BOOL,wt.BOOL,wt.LPCWSTR)
wait=bind('WaitForSingleObject',wt.DWORD,wt.HANDLE,wt.DWORD)
signal=bind('SetEvent',wt.BOOL,wt.HANDLE)
close=bind('CloseHandle',wt.BOOL,wt.HANDLE)
mutex=bind('CreateMutexW',wt.HANDLE,ct.c_void_p,wt.BOOL,wt.LPCWSTR)
N=64
class Current:
 note='live'
 def update(self,cam):return self.value
def main():
 os.environ.pop('EDPT_TRACE178',None)
 ap=argparse.ArgumentParser()
 ap.add_argument('--scale',type=int,choices=(5,),default=5)
 ap.add_argument('--depth',type=int,choices=range(1,9),default=4)
 ap.add_argument('--scene',choices=['auto','station','space','hangar'],default='auto')
 ap.add_argument('--sign',type=int,choices=(-1,1),default=-1)
 ap.add_argument('--check',action='store_true')
 ap.add_argument('--test',action='store_true')
 ap.add_argument('--lamps178',nargs=2,type=int,metavar=('A','B'))
 ap.add_argument('--dlss',choices=('rr','sr'),default='rr')
 a=ap.parse_args()
 pair178=None
 if a.test:os.environ['EDPT_CAPTURE178']='TestLicht178.bin'
 if a.lamps178:
  if not a.test:ap.error('--lamps178 requires isolated --test')
  from analyse178 import records
  saved=list(records(Path(os.getenv('EDPT_LAMPS204','Licht178.bin'))))
  if not all(0<=i<len(saved) for i in a.lamps178):ap.error('invalid lamp index')
  pair178=[saved[i][3] for i in a.lamps178]
  counter178=0
 if a.dlss!='off':
  if a.scale!=5:ap.error('DLSS requires 4K output')
  run.Native103.binary='neural.exe'
  if a.dlss=='sr':os.environ['EDPT_SR']='1'
  else:os.environ.pop('EDPT_SR',None)
 print('Modus',{'rr':'DLSS Ray Reconstruction','sr':'DLSS Super Resolution','off':'Nativ'}[a.dlss])
 prefix='Local'+chr(92)+('Test203.' if a.test else 'EDPT203.')
 lock=mutex(None,True,prefix+'Owner')
 if not lock or ct.get_last_error()==183:raise RuntimeError('Ein EDPT-Sender laeuft bereits')
 r=run.Renderer();light=Lighting(a.scene,a.sign);light.sun=Current()
 try:
  initial='hangar' if light.context.update()=='hangar' else 'station'
  r.open(a.scale,initial)
  r.gpu.raw_only=True
  print('DXR 2560x1440 | Ausgabe',r.gpu.size)
  if a.check:
   for name in ('station','hangar','station'):
    r.switch(name)
    r.draw(run.camera94(),depth=a.depth,history=False)
    assert len(r.gpu.raw)==768*432*4*a.scale*a.scale
    assert struct.unpack_from('<I',run.buf,20000)[0]==11
    if name=='hangar':
     assert all(struct.unpack_from('<8f',run.buf,20064+i*32)==(0.,)*8 for i in (6,7))
    print(name,'GPU OK')
   return
  go=event(None,False,False,prefix+'Request');done=event(None,False,False,prefix+'Done')
  if not go or not done:raise ct.WinError(ct.get_last_error())
  meter190=timing190.Timing(a.test)
  with mmap.mmap(-1,200,tagname=prefix+'Timing190') as clock190, mmap.mmap(-1,lights166.SIZE,tagname=prefix+'Buffer') as mem:
   passes171=os.getenv('EDPT_WORLD_PASSES','4')
   if passes171 not in ('1','2'):passes171='4'
   mask203=passes171=='1' and os.getenv('EDPT_GPU199')=='1' and lights166._predict is not None
   struct.pack_into('<I',mem,lights166.SIZE-4,203 if mask203 else 0)
   exposure173=None
   info166='Start';world169=0
   count203=0
   fixture166=Path('verify/volumes.bin').read_bytes() if a.test else None
   print('Initialisiere Bildkanal ...')
   g=r.gpu
   g.p.stdin.write(struct.pack('<II',0xfffffffc,int(a.test)));g.p.stdin.flush()
   if g.p.stdout.read(4)!=b'MAP1':raise RuntimeError('Bildkanal')
   g.mapped103=True
   r.draw(run.camera94(),depth=a.depth,history=False)
   print('Bildkanal aktiv | V20.4 GPU-Rueckweg bereit. Im Cockpit F10, dann F11.',flush=True)
   print("Lichtberechnung", "C++" if lights166._predict else "Python", flush=True)
   timings=[];detail188=[];hits198=[]
   gaps189=[];cycles189=[];priorStart189=priorEnd189=priorScene189=None
   # Validate the first frame synchronously. Then allow the game to submit HUD
   # work as soon as the texture copy and its fence are queued on D3D12.
   def queued():
    nonlocal released
    if not valid or token!=mem[:8]:return
    struct.pack_into('<I',mem,24,a.scale)
    mem[8:16]=token
    released=time.perf_counter()
    signal(done)
   valid=False
   released=None
   g.queued167=queued
   replay=[]
   pending202=set(['Weltraum','Station','Hangar']) if os.getenv("EDPT_PROFILE202") and not a.test else set()
   if pending202:print('Profil aktiv. 14 Messungen je Szene ab 24 stabilen Weltframes. Bildrate waehrend der Messungen reduziert.',flush=True)
   last=0;count=0;requests=0;err='';prev=struct.unpack_from('<Q',mem,16)[0];prior=None
   if a.test:
    import subprocess
    client=subprocess.Popen([str(Path(os.getenv('EDPT_CLIENT204','verify/client.exe')).resolve())],cwd='verify')
    deadline=time.monotonic()+180
   while True:
    if a.test:
     if client.poll() is not None:
      if client.returncode:raise RuntimeError('Testclient '+str(client.returncode))
      if replay and os.getenv('EDPT_CLIENT204'):np.savetxt('times204.csv',np.array(replay)*1000,delimiter=',')
      if replay:print('Replay median ms (lights, render, worker, GPU, queue, grid, DXR, NGX, output)',np.median(replay,axis=0)*1000)
      print(meter190.report(),flush=True)
      if not meter190.matches:raise RuntimeError('Kein Zeitstempel-Paar')
      print('IPC replay passed',flush=True)
      return
     if time.monotonic()>deadline:
      client.kill();client.wait();raise TimeoutError('Testclient')
    state=wait(go,100)
    if state==0:
     arrival190=timing190.now()
     received=time.perf_counter()
     released=None
     requests+=1
     token=mem[:8]
     meter190.request(clock190,token,arrival190)
     try:
      raw=mem[32:744]
      key,f,_,support,cam,_,_=rx.decode(raw)
      if a.test and os.getenv("EDPT_CLIENT204"):f=requests
      if key[2]!=2 or support!=33:raise ValueError('Pose/Geometrie')
      d=struct.unpack_from('<6d',mem,744)
      if not all(math.isfinite(x) and 0<=x<1e10 for x in d[3:]):raise ValueError('RGB')
      q=rx.SHIP.unpack_from(raw)[-5:-1]
      light.sun.value=(local(d[:3],q),d[3:]) if max(d[3:])>0 else ((0,1,0),(0,0,0))
      profile,illum=light.sample(None)
      if profile!=r.name:
       prior=None; r.switch(profile)
      # Build the current geometry on the GPU while CPU light fitting runs.
      world169=struct.unpack_from('<I',mem,792+N)[0]
      count203=struct.unpack_from('<I',mem,796+N)[0] if world169==401 else 0
      bytes191=(2476804 if count203&0x80000000 else 1440004+12*count203) if world169==401 else (232243200 if world169 else 0)
      if world169 in (352,356,401):
       g.p.stdin.write(struct.pack('<I',0xfffffffb)+cam[:64])
       g.p.stdin.flush()
      t0=time.perf_counter()
      if passes171=='1':
       if prior!=(key,f-1) or not world169 or exposure173 is None:
        exposure173=lights166.Exposure173()
       exposure173.trace.clear()
      if pair178 and world169:
       fixture166=pair178[counter178%2]
       counter178+=1
      if a.test and os.getenv("EDPT_COLD204"):lights166._cache198.clear()
      info166=lights166.prepare(mem,cam,fixture166,exposure173,
          256 if profile=="hangar" and os.getenv("EDPT_FULL182")!="1" else None)
      if world169 and mask203 and struct.unpack_from('<I',mem,lights166.OUTPUT+4)[0]==0xF1990001:
       scene203=2 if profile=='hangar' else int(light.note.startswith('station'))
       if a.test:scene203=int(os.getenv("EDPT_SCENE203","2"))
       struct.pack_into('<I',mem,lights166.OUTPUT+4,0xF2030000+scene203)
      if world169:hits198.append(set(lights166._hits198))
      if exposure173:
       info166+=' Gain '+str(exposure173.trace)
      t1=time.perf_counter()
      r.draw(cam,depth=a.depth,history=prior==(key,f-1),illum=illum)
      prior=(key,f)
      valid=bool(g.hit&1)
      if not valid:
       raise ValueError('Keine Geometrie im Bild')
      if released is None and token==mem[:8]:struct.pack_into('<I',mem,24,a.scale)
      count+=1;err=''
      t2=time.perf_counter()
      meter190.finish(token,(t2-received)*1000)
      row=(t1-t0,t2-t1,t2-received,g.ms/1000,(released or t2)-received,*(ms/1000 for ms in g.parts))
      # Exclude pauses and scene changes from the per-request medians.
      if priorEnd189 is not None and 0 <= received-priorEnd189 < .25 and priorScene189==(key,r.name):
       gaps189.append((received-priorEnd189)*1000)
       cycles189.append((received-priorStart189)*1000)
      priorStart189,priorEnd189,priorScene189=received,t2,(key,r.name)
      timings.append(row);detail188.append(g.grid188)
      if a.test and world169:print("Grid188",*g.grid188)
      if a.test and g.hit>>1:
       replay.append(row)
     except (ValueError,ArithmeticError,struct.error) as exc:
      valid=False
      if released is None and token==mem[:8]:struct.pack_into('<I',mem,24,0)
      err=str(exc)
     if released is None and token==mem[:8]:
      mem[8:16]=token;signal(done)
    elif state!=258:raise ct.WinError(ct.get_last_error())
    now=time.monotonic()
    if now-last>=1:
     if pending202 and requests:
      from effekte202 import report
      for scene in sorted(pending202):
       try:
        text202=report(Path('Effekte203-'+scene+'.csv'))
        if text202:
         pending202.remove(scene)
         print(scene+'\\n'+text202,flush=True)
       except OSError:pass
     applied=struct.unpack_from('<Q',mem,16)[0];skipped=struct.unpack_from('<I',mem,28)[0]
     msg='ERSATZ AKTIV' if applied>prev else 'KEIN ERSATZ'
     if not count and not a.test:
      snapshot=rx.snapshot(rx.NAME)
      msg+=' | '+('Scene.V1 fehlt - F10 pruefen' if isinstance(snapshot,str) else 'Kamera vorhanden - F11 / HUD / Meshes pruefen')
     stats='GPU-Textur 4K' if count else 'keine Ausgabe'
     line=f'{time.ctime()} {msg} | Samples {passes171} Bounces {a.depth} | {g.size[0]}x{g.size[1]} {a.dlss} {r.name} {light.note} | {info166} | Welt {world169} | DXR-Gitterpixel ca. {(g.hit>>1) if count else 0} | {stats} | Anfragen {requests} Antworten {count} | angewendet {applied-prev} | unterdrueckte Draws zuletzt {skipped} {err}'
     if world169==401:line+=f' | Maske203 {int(bool(count203&0x80000000))} Leuchtpixel {count203&0x7fffffff} ueberAltlimit {int((count203&0x7fffffff)>262144)}'
     line+=' | V204 DLSS Quality 2560x1440 -> 3840x2160'
     line+=' | Sekundaerlicht '+('RIS2' if passes171=='1' and not os.getenv('EDPT_FULL_LAMPS200') and not os.getenv('EDPT_EXACT199') else 'voll')
     line+=' | V204 '+','.join(k for k in ('DI','CB','SLICES','ASYNC','BUDGET') if os.getenv('EDPT_'+k+'204'))
     if count:line+=f' | CPU-Paket {bytes191} Bytes'
     line+=' | Profil '+('Tessellierung' if os.getenv('EDPT_ADAPTIVE193') and os.getenv('EDPT_REBUILD188') and not os.getenv('EDPT_SHARED182') else 'Kompakt' if os.getenv('EDPT_DENSE192') and os.getenv('EDPT_REBUILD188') and not os.getenv('EDPT_SHARED182') else 'Direkt' if os.getenv('EDPT_DIRECT189') else 'Adaptiv' if os.getenv('EDPT_DYNAMIC_GRID189') else 'Schnellbau' if os.getenv('EDPT_FAST_BUILD189') and os.getenv('EDPT_REBUILD188') else 'Neubau' if os.getenv('EDPT_REBUILD188') else 'Refit' if os.getenv('EDPT_REFIT188') else 'Vergleich')
     if timings:
      prep,draw,total,gpu,ready,grid,rays,ngx,output=np.mean(timings,axis=0)*1000
      line+=f' | GPU {gpu:.2f} ms Licht {prep:.1f} ms Renderaufruf {draw:.1f} ms Worker {total:.1f} ms Freigabe {ready:.1f} ms | Gitter {grid:.2f} DXR {rays:.2f} NGX {ngx:.2f} Ausgabe {output:.2f} ms'
      copy188,check188,verts188,blas188,tl188=np.mean(detail188,axis=0)[:5]
      full188,reuse188,refit188=np.sum(detail188,axis=0)[5:8].astype(int)
      cells197=[row[8] for row in detail188 if row[8]>0]
      mean197=int(np.mean(cells197)) if cells197 else 0
      line+=f" | UHD 3840x2160 | Gitterzellen {mean197} | BLAS-Dreiecke {2*mean197}"
      line+=f' | Kopie {copy188:.2f} Vergleich {check188:.2f} Vertices {verts188:.2f} BLAS {blas188:.2f} TLAS {tl188:.2f} ms | Neubau {full188} Wiederverwendung {reuse188} Refit {refit188}'
      if gaps189:
       line+=f' | Intervall {np.median(cycles189):.2f} ms Pause nach Worker {np.median(gaps189):.2f} ms'
      gaps189.clear();cycles189.clear()
      if hits198:
       line+=' | Lichtcache Frames '+str(len(hits198))+' '+' '.join(k+'='+str(sum(k in hit for hit in hits198)) for k in 'DTUCPS')
       hits198.clear()
      timings.clear();detail188.clear()
     if last:line+=f' | Angewendet/s {(applied-prev)/(now-last):.2f} Zeitraum {now-last:.3f} s'
     if count:line+=meter190.report()
     print(line,flush=True)
     with open('Test203.log' if a.test else 'Live204.log','a') as log:print(line,file=log)
     last=now;prev=applied;count=0;requests=0
 finally:r.close();close(lock)
if __name__=='__main__':
 try:main()
 except KeyboardInterrupt:pass
