import sys
import scene,studio,numpy as np,struct
from pathlib import Path
from PIL import Image
scene.W,scene.H=3840,2160
name=sys.argv[1] if len(sys.argv)>1 else '16544_70731_4839562'
root=scene.GAME/'edpt-full-v140'/name
out=Path('hdrcheck')/root.name
out.mkdir(exist_ok=True)
class Replay(type(root)):
    def __truediv__(self,key):
        if key=='sky.raw':return out/key
        return Path(self)/key
z=scene.plane(root/'4.raw')
i,v,_=np.fromfile(root/'hud0.delta','<u4',offset=24).reshape(-1,3).T
sky=np.zeros(z.size,'<u4')
sky[i]=v
sky[z.ravel()>=2.5e-7]=0
with (out/'sky.raw').open('wb') as fp:
 fp.write(struct.pack('<4I',3840,2160,26,15360))
 sky.tofile(fp)
def check(step,*args):
 mask=z.ravel()<2.5e-7
 for sun in [False,True]:
  for j in range(8):im,_=step(j,sun=sun)
  a=np.frombuffer(step(8,sun=sun,hdr=True),'<u4')
  assert np.array_equal(a[mask],sky[mask])
  assert np.any(a[mask])
  im.convert('RGB').resize((768,432)).save(out/('sun.png' if sun else 'dark.png'))
  if not sun:dark=a
  else:
   assert np.any(a!=dark)
   print('Sky exact',mask.sum(),'nonzero',np.count_nonzero(sky),'sun changed',np.sum(a!=dark))
studio.run=check
scene.render(Replay(root),out,None,False,interactive=True)
