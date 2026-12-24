import numpy as np,csv,json
from pathlib import Path
from sunshine import GAME
folder=GAME/'edpt-full-v140/18364_22187_1804484'
out=Path('../V147/results')/folder.name/'uhd'
report=json.loads((out/'placement.json').read_text())
seq,idx,*_=next(v for v in report['tests'] if v[-1])
row=list(csv.DictReader((folder/'draws.csv').open()))[seq-1]
def buf(k):return np.fromfile(folder/(row[k]+'.buf'),'<f4')
cb=buf('cb1').reshape(-1,4)[int(row['cbOffset']):]
rec=buf('vs33').reshape(-1,84)[idx]
q=rec[2:4].view('<u2').astype(float)/32767-1
q/=np.linalg.norm(q)
u=q[:3]
I=np.eye(3)
rot=(2*q[3]**2-1)*I+2*np.outer(u,u)+2*q[3]*np.cross(u,I)
basis=cb[276:279,:3]
T=basis@rot.T
eye=rot@(cb[274,:3]-rec[4:7])/rec[1]
print(eye,T,rec[1])
print(cb[[290,292]])
import sys,struct
sys.path.insert(0,str(Path('../V147').resolve()))
import scene,sun
scene.W,scene.H=3840,2160
depth=scene.plane(folder/'4.raw')
_,star,tangent=sun.solar(folder,depth,report['fov'])
assert np.allclose(-basis@cb[290,:3],star[:3],atol=.02)
assert np.allclose(cb[292,:3]/256/np.pi,star[3:],rtol=.01)
assert np.isclose(rec[1],1.) and np.linalg.norm(eye-[0,1.118,2.24])<.15
atlas=np.zeros((*depth.shape,4),'<u4')
for j in range(3):
 x=scene.plane(folder/f'{j}.raw')
 bits=10 if j==0 else 8
 for k in range(3):
  atlas[:,:,j]|=np.rint(x[:,:,k]*((1<<bits)-1)).astype('u4')<<(k*bits)
atlas[:,:,3]=np.ascontiguousarray(depth,'<f4').view('<u4')
atlas[~((depth>.025/9)&(depth<=1))]=0
with open('material150.bin','wb') as f:
 f.write(struct.pack('<4f',*eye,1080/np.tan(np.radians(report['fov']/2))))
 for v in T:f.write(struct.pack('<4f',*v,0))
 atlas.tofile(f)
