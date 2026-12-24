import scene,studio,numpy as np
from pathlib import Path
from PIL import Image
def compare(step,*args):
 for mesh in [1,0]:
  for sun in [False,True]:
   for i in range(6): im,ms=step(i,mesh=mesh,sun=sun)
   a=np.array(im.convert('RGB')).astype(float)
   if not sun:base=a
   else:
    d=a-base
    print(mesh,d.mean(),d.max(),(d.max(2)>10).sum())
    Image.fromarray(np.clip(d*2,0,255).astype('u1')).resize((480,270)).save('solar'+str(mesh)+'.png')
studio.run=compare
scene.render(scene.GAME/'edpt-full-v140/16544_70731_4839562',Path('checksun'),None,False,interactive=True)
