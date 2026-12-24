from scene import *
from channels import hud_transfer,preview_hud
f=GAME/'edpt-full-v140/18364_22187_1804484'
out=Path('E:/KI/EDPT/DOT/V147/results')/f.name/'uhd'
im=Image.open(out/'dxr.png')
t=hud_transfer(f,*im.size)
a=preview_hud(im,t,1.5)
a.resize((960,540)).save('hudtest.png')
a.save('hudtest4k.png')
