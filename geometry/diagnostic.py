import retained,re
from collections import Counter
class Events:
    def __init__(self,log):
        self.log=log
        self.begin=time.monotonic()
        self.counts=Counter()
        self.sent=set()
        self.last=None
        self.lines=0
    def flush(self):
        if self.counts:
            record=dict(event='summary',utc_ns=time.time_ns(),interval_s=round(time.monotonic()-self.begin,4),counts=dict(self.counts),last=self.last)
            self.log.info(json.dumps(record))
            print('SUMMARY',record['interval_s'],dict(self.counts),'current',self.last,flush=True)
            self.lines+=1
        self.begin=time.monotonic()
        self.counts.clear()
        self.sent.clear()
    def event(self,mode,reason,freeze):
        if time.monotonic()-self.begin>=2:self.flush()
        good=reason=='accepted'
        category=re.sub(r'\d+','#',reason)[:64]
        if reason=='duplicate' or reason=='busy':category='no new frame'
        if len(self.counts)>=12 and category not in self.counts:category='other'
        self.counts[category]+=1
        key=(mode,category,freeze)
        changed=key!=self.last
        recovering=good and self.last and self.last[1] not in ('accepted','no new frame')
        self.last=key
        tag=('RECOVERY' if recovering else mode,category,freeze)
        if changed and tag not in self.sent and (len(self.sent)<6 or (recovering and not any(x[0]=='RECOVERY' for x in self.sent))):
            self.sent.add(tag)
            print(tag[0],freeze or '-',reason,flush=True)
            self.lines+=1
            return True
        return False
from diagnostic_core import *
import os,logging,logging.handlers,argparse,math,zlib
from types import SimpleNamespace

def capture(raw):
    if isinstance(raw,str):return {}
    b=SHIP.unpack_from(raw)
    a=rx.FMT.unpack_from(raw,112)
    def finite(seq):return [x if math.isfinite(x) else None for x in seq]
    return dict(pid=b[5],session=b[4],frame=b[3],valid=b[6],support=b[7],ship=finite(b[9:]),
                cameraFrame=a[4],cameraPid=a[6],origin=finite(a[7:10]),position=finite(a[10:13]),
                view=finite(a[13:29]),projection=finite(a[29:45]))

def camera(raw,reader,basis):
    a=rx.FMT.unpack_from(raw,112)
    s=SHIP.unpack_from(raw)
    c=np.linalg.inv(np.array(a[13:29]).reshape(4,4))
    c[3,:3]=np.array(a[10:13])+a[7:10]
    local=c@np.linalg.inv(rx.model(np.array(s[12:16]),s[16],s[9:12]))
    return SimpleNamespace(data=basis,aspect=reader.aspect,info=dict(frame=reader.last,aspect=reader.aspect,origin=a[7:10],
        ship=s[9:],position=local[3,:3].tolist(),rotation=local[:3,:3].flatten().tolist(),
        localView=np.linalg.inv(local).flatten().tolist(),projection=a[29:45]))

def mask(value):
    value=value.upper()
    if value in ('NONE','OFF'):return ''
    if value=='ALL':return 'CGL'
    if not value or set(value)-set('CGL'):raise ValueError('use C G L CG CL GL ALL NONE')
    return ''.join(x for x in 'CGL' if x in value)

class Diagnose:
    production=False
    gray=False
    def __init__(self,gpu,root=SHARED,name=NAME,freeze='none',log='diagnostic'):
        self.gpu=gpu
        self.reader=Reader(name)
        self.feed=Feed(root)
        self.light=Light(root)
        self.clock=emissive.Clock(root)
        self.freeze=mask(freeze)
        self.control=HOME/'diagnostic.control' if log=='production' else HOME/(log+'.control')
        self.start=time.time_ns()
        self.snap=None
        self.last_poll=0
        self.mode='WAIT'
        self.draws=0
        self.nextlog=0
        self.log=logging.getLogger(log)
        self.log.setLevel(logging.INFO)
        self.handler=logging.handlers.RotatingFileHandler(HOME/(log+'.jsonl'),maxBytes=8*1024*1024,backupCount=2,encoding='utf8')
        self.log.addHandler(self.handler)
        self.events=Events(self.log)
        self.preview=None
        self.pool=ThreadPoolExecutor(1)
        self.refresh=None
        self.nextcheck=0
    def close(self):
        self.pool.shutdown(wait=True)
        self.events.flush()
        self.log.removeHandler(self.handler)
        self.handler.close()
    def tick(self,force=False):
        now=time.monotonic()
        if force or now-self.last_poll>=.1:
            self.last_poll=now
            self.feed.poll()
            try:
                if self.control.stat().st_mtime_ns>self.start:
                    self.freeze=mask(self.control.read_text().strip())
            except (OSError,ValueError):pass
        r=self.reader
        raw=snapshot(r.name)
        status,data=r.poll(raw)
        seen=capture(raw)
        m=self.feed.previous if self.feed.pub else {}
        f=self.freeze
        old=self.snap
        self.mode='HOLD' if old else 'WAIT'
        reason=status
        lightRaw=clockRaw='no pair'
        try:
            check(data is not None,status)
            incoming=camera(raw,r,data)
            seen.update(localPosition=incoming.info['position'],localRotation=incoming.info['rotation'])
            scope=r.source[:2]
            check(r.source[2]==(2 if r.name==NAME else 1),'channel')
            sun=self.light.sample(scope,r.last)
            fx=self.clock.sample(scope,r.last)
            lightRaw=self.light.label()
            clockRaw=dict(label=self.clock.label(),lastValid=self.clock.last)
            if sun!=FALLBACK:lightRaw=dict(label=lightRaw,constants=struct.unpack('<8f',sun))
            check(old is None or not f or scope==old.scope,'session changed: release ALL with NONE')
            check(not(old and f=='CGL'),'all frozen')
            ident=self.feed.join(r.source,r.last,r.support)
            m=self.feed.valid[0]
            check(time.monotonic()-self.feed.changed<2,'stale geometry')
            pinC=old and 'C' in f
            pinG=old and 'G' in f
            pinL=old and 'L' in f
            if pinG:
                check(self.gpu.active==old.identity and ident[2]==old.identity[2],'frozen geometry mismatch')
                ident=old.identity
            if not pinL:
                # Optional V623 defaults only until a verified source has been used.
                if not self.production or (old and old.lighting.sun!=FALLBACK):
                    check(sun!=FALLBACK,'sun '+self.light.status)
                if not self.production or (old and old.lighting.fx[2]>=0):
                    check(fx[2]>=0,'clock stale/missing')
            cam=old.cam if pinC else incoming
            lighting=old.lighting if pinL else SimpleNamespace(sun=sun,fx=fx,info=dict(
                frame=self.light.last,clockFrame=self.clock.last,slice=fx[2],gain=fx[0],bounce=fx[1],
                sign=self.light.sign,hdr=self.light.hdr,constants=struct.unpack('<8f',sun)))
            if not pinG and ident!=self.gpu.active:
                attrs=Attributes(SHARED)
                attrs.color=not self.gray
                token,buf,total=attrs.read(ident[2])
                if not self.production:check(sum(bool(v) for v in token[2].values())>=min(1,len(ident[2])),'waiting for material manifest')
                if not self.production:check(total==len(set(x[0] for _,x in ident[2])),'waiting for decoded attributes')
                check(time.monotonic()-r.when<1,'asset load stale')
                self.gpu.commit(ident,self.feed)
                self.gpu.vertices(buf,total)
                self.digest=hashlib.sha256(buf).hexdigest()
                self.attrs=attrs
                self.attrs.token=token
                self.nextcheck=time.monotonic()+1
            if self.production and not pinG:
                # Revalidate static cache in the background. Never downgrade a good binding on a partial read.
                if self.refresh and self.refresh.done():
                    job,self.refresh=self.refresh,None
                    if self.owner is self.attrs:
                        try:token,buf,total=job.result()
                        except Exception:token=buf=None
                        if buf is not None and total>=self.gpu.matches:
                            oldbuf=self.attrs.token
                            def intact(i):
                                return all(not v or token[i].get(k) for k,v in oldbuf[i].items())
                            if intact(2) and intact(3) and sum(bool(x) for x in np.frombuffer(buf,'<u4',8192,36864)[::8])>=self.gpu.emitcount:
                                self.gpu.vertices(buf,total)
                                self.digest=hashlib.sha256(buf).hexdigest()
                                self.attrs.token=token
                if not self.refresh and now>=self.nextcheck:
                    self.owner=self.attrs
                    self.refresh=self.pool.submit(self.attrs.read,ident[2])
                    self.nextcheck=now+1
            geo=old.geo if pinG else dict(publisher=m['publisher'],revision=m['revision'],frame=m['frame'],
                support=m['support'],assets=self.digest,blas=self.gpu.stats[0],tlas=self.gpu.stats[1])
            image=self.gpu.render(cam.data,lighting.sun,lighting.fx)
            candidate=SimpleNamespace(scope=scope,cam=cam,lighting=lighting,identity=ident,geo=geo,image=image,
                crc=zlib.crc32(image.tobytes()),frame=r.last)
            if self.preview:self.preview.offer(candidate)
            self.snap=candidate
            self.draws+=1
            self.mode=('HOLD' if f=='CGL' else 'PARTIAL') if f else ('LIVE' if r.name==NAME else 'SIM')
            reason='accepted'
        except (ValueError,OSError,KeyError,TypeError,OverflowError,RuntimeError,MemoryError,struct.error,np.linalg.LinAlgError) as err:
            reason=str(err)[:120]
        s=self.snap
        transition=self.events.event(self.mode,reason,f)
        if transition or reason=='accepted':
            applied=None if not s else dict(scope=s.scope,frame=s.frame,camera=s.cam.info,geometry=s.geo,light=s.lighting.info,crc=s.crc)
            self.log.info(json.dumps(dict(utc_ns=time.time_ns(),mono=now,run=self.start,freeze=f,state=self.mode,
                reason=reason,raw=seen,scene=status,feed=self.feed.reason,geometry={k:(m.get(k) if type(m.get(k)) in (int,str,bool) else None) for k in ('pid','session','frame','revision','publisher','active','support')},
                sun=lightRaw,clock=clockRaw,applied=applied),separators=(',',':'),allow_nan=False))
        self.caption='DOT DIAG '+self.mode+' freeze='+(f or '-')+' '
        if s:self.caption+=f'C{s.cam.info["frame"]} G{s.geo["revision"]} L{s.lighting.info["frame"]} slice{s.lighting.fx[2]} '
        self.caption+=reason[:52]
        return s

def run(args,worker=GPU,root=SHARED,name=NAME,production=False):
    if not args.headless:
        mutex=C.WinDLL('kernel32',use_last_error=True).CreateMutexW
        mutex.argtypes=[H,W.BOOL,W.LPCWSTR]
        mutex.restype=H
        guard=mutex(None,False,'Local\\DOT.Diagnostic.Retained')
        if not guard or C.get_last_error()==183:sys.exit('DOT preview already running or unavailable')
        for label in ['DOT DIAG','V6.23','V4.3 | heuristic']:
            found=[]
            @C.WINFUNCTYPE(C.c_int,H,H)
            def visit(hwnd,param):
                buf=C.create_unicode_buffer(512)
                U.GetWindowTextW(H(hwnd),buf,512)
                if U.IsWindowVisible(H(hwnd)) and (buf.value.startswith(label) or buf.value.endswith(label)):found.append(True)
                return 1
            U.EnumWindows(visit,0)
            if found:sys.exit('Close existing DOT preview first.')
    if args.scale==2:
        from geometry import Native2x
        worker=Native2x
    if getattr(args,'gi_samples',1)>1:
        import quality_worker
        worker=quality_worker.worker(args.scale,args.gi_samples)
    with worker() as gpu:
        diag=Diagnose(gpu,root,name,args.freeze,'production' if production else 'diagnostic')
        diag.production=production
        diag.gray=getattr(args,'gray',False)
        if production:
            diag.light=Light(root,args.sign,args.hdr)
            diag.clock=emissive.Clock(root,args.gain,args.bounce)
        lastcrc=None
        changes=0
        try:
            if not args.headless:diag.preview=retained.Preview(scale=args.scale)
            start=time.monotonic()
            while not args.seconds or time.monotonic()-start<args.seconds:
                tick=time.monotonic()
                if diag.preview and not diag.preview.pump():break
                try:
                    snap=diag.tick()
                    if snap:
                        changes+=int(lastcrc is not None and lastcrc!=snap.crc)
                        lastcrc=snap.crc
                except Exception as e:
                    if diag.events.event('HOLD' if diag.snap else 'WAIT',str(e)[:100],diag.freeze):
                        diag.log.info(json.dumps(dict(event='exception',error=str(e)[:120],utc_ns=time.time_ns())))
                time.sleep(max(.001,1/30-time.monotonic()+tick))
        finally:
            if diag.preview:diag.preview.close()
            diag.close()
        return diag.draws,changes

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--freeze',default='none')
    p.add_argument('--seconds',type=int,default=0)
    p.add_argument('--headless',action='store_true')
    p.add_argument('--set')
    p.add_argument('--scale',type=int,choices=(1,2),default=1)
    p.add_argument('--gi-samples',type=int,choices=(1,2,4),default=1)
    args=p.parse_args()
    if args.set:
        f=mask(args.set) or 'NONE'
        temp=HOME/f'diagnostic-{os.getpid()}.tmp'
        temp.write_text(f)
        temp.replace(HOME/'diagnostic.control')
        print('Freeze:',f)
    else:
        run(args)
