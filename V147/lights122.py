import numpy as np
from channels import unpack26

def lights(em,zbuf,fov,ev):
    h,w=em.shape
    scale=2*np.tan(np.radians(fov/2))/h
    y,x=np.where((em!=0)&(zbuf>0))
    z=.025/zbuf[y,x]
    e=unpack26(em[y,x])
    keep=(e.max(1)>.05)&np.isfinite(z)&(z<50000)
    x,y,z,e=[a[keep] for a in (x,y,z,e)]
    # Cluster in image tiles and depth bands, using a real emitter pixel as representative.
    key=(np.floor(np.log2(z)*5).astype('i8')*64+x*16//w)*64+y*10//h
    _,indices=np.unique(key,return_inverse=True)
    boxes=[]
    for j in range(len(np.unique(key))):
        ids=np.flatnonzero(indices==j)
        weights=e[ids].mean(1)
        cx,cy=np.average(x[ids],weights=weights),np.average(y[ids],weights=weights)
        k=ids[np.argmin((x[ids]-cx)**2+(y[ids]-cy)**2)]
        power=(e[ids]*(z[ids,None]*scale)**2).sum(0)
        boxes.append((power.mean()/z[k]**2,z[k],int(y[k]*w+x[k]),power))
    selected=[]
    for near in (True,False):
        selected+=sorted([b for b in boxes if (b[1]<10)==near],key=lambda b:-b[0])[:16 if near else 32]
    table=np.zeros((49,4),'<f4')
    table[0,0]=len(selected)
    table[0,1]=2**ev
    for i,(_,_,index,power) in enumerate(selected,1):
        table[i,0]=index
        table[i,1:]=power
    print(len(selected),'Lichtgruppen aus Originalemission')
    return table.tobytes()
