import run,sys,os,numpy as np,struct
if 'sr' in sys.argv:os.environ['EDPT_SR']='1'
run.Native103.binary='neural.exe'
r=run.Renderer()
try:
 r.open(5,'station')
 for j in range(12):
  pic=r.draw(run.camera94(yaw=j*.1,pitch=-12),illum=struct.pack('<8f',0,1,0,0,1,1,1,1))
  g=r.gpu
  if j in [0,5,11]:
   mask=np.frombuffer(g.raw,'u1')[3::4]&1
   rgb=np.asarray(pic).reshape(-1,3)[mask!=0]
   print(j,g.ms,mask.sum(),np.percentile(rgb,[5,50,95]),flush=True)
   assert mask.sum()>50000 and np.std(rgb)>5
 pic.thumbnail((640,360));pic.save('sr.png' if 'sr' in sys.argv else 'rr.png')
finally:r.close()
