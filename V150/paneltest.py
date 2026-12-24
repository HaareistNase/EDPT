import run,struct,numpy as np
run.Native103.binary='neural.exe'
r=run.Renderer()
try:
 r.open(5,'station');g=r.gpu;g.raw_only=True
 for yaw in (0,-50,50,-55,0):
  r.draw(run.camera94(yaw,-5,fov=61.5),illum=struct.pack('<8f',.6,.8,0,0,1,1,1,1))
  a=np.frombuffer(g.raw,'u1').reshape(2160,3840,4)[:,:,3]
  print('yaw',yaw,'panel',np.sum(a==131),'other',np.sum(a==3))
  assert not np.any(a==131) and np.count_nonzero(a)>50000
  assert np.all((a<=67)&((a==0)|((a&1)==1)))
finally:r.close()
