import run,struct,numpy as np
from PIL import Image
run.Native103.binary='neural.exe'
r=run.Renderer()
try:
 r.open(5,'station');g=r.gpu;g.raw_only=True
 for yaw in [-50,50]:
  r.draw(run.camera94(yaw,-6,fov=61.5),history=False,illum=struct.pack('<8f',-.6,.8,0,0,1,1,1,1))
  a=np.frombuffer(g.raw,'u1').reshape(2160,3840,4)
  mask=a[:,:,3]==131
  print(yaw,mask.sum(),(a[:,:,3]==3).sum())
  assert mask.sum()>2000
finally:r.close()
