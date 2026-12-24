import scene,studio,numpy as np
from pathlib import Path
from PIL import Image
import sys
def compare(step,*args):
    for strength in [1,0]:
        for j in range(16):im,ms=step(j,mesh=strength)
        a=np.array(im)[:,:,:3]
        mask=np.array(Image.open(out/'diffuse.png')).max(2)==0
        mask&=np.array(Image.open(out/'specular.png')).min(2)>100
        roi=np.zeros_like(mask)
        roi[736:826,438:556]=True
        roi[736:826,980:1098]=True
        b=a[roi&mask]
        print('mesh',strength,'metal',len(b),np.percentile(b,[10,50,90]),'avg',b.mean(),'scene',a.mean())
        im.convert('RGB').resize((768,432)).crop((155,310,610,432)).save(sys.argv[1]+str(strength)+'.png')
studio.run=compare
scene.W,scene.H=1536,864
out=Path('check')
scene.render(scene.GAME/'edpt-full-v140/16544_42562_4601578',out,None,False,interactive=True)
