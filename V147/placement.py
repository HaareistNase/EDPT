import numpy as np,struct,csv,json
from pathlib import Path
from collections import Counter

def build(folder,out):
    info=json.loads((out/'geometry.json').read_text())
    rows=list(csv.DictReader((folder/'draws.csv').open()))
    files={}
    def buf(id):
        if id not in files:files[id]=np.memmap(folder/(id+'.buf'),'u1','r')
        return files[id]
    z=np.memmap(folder/'4.raw','u1','r')
    w,h,fmt,pitch=struct.unpack_from('<4I',z)
    if fmt!=20:return None
    depth=z[16:].reshape(h,pitch)[:,:8*w].view('<f4')[:,::2]
    local=np.memmap(out/'local.mesh','u1','r')
    log=[];verts=[];indices=[];nv=0;tri=0;seen=set()
    fov=None
    for record in info['draws']:
        m=info['meshes'][record['mesh']]
        if 'local_offset' not in m or record['vs'] not in {0x1393c4a69e90b3f7,0x2778ca603b194db9,0x1bc4d64051efdef,0xb2652ac486875e77}:continue
        row=rows[record['seq']-1]
        if row.get('cb1','0')=='0' or row['stride0']!='8':continue
        try:
            a=buf(row['vb0']).view('<u4')
            t=buf(row['vs33']).view('<f4').reshape(-1,84)
            cb=buf(row['cb1']).view('<f4').reshape(-1,4)[int(row['cbOffset']):]
        except (FileNotFoundError,ValueError):continue
        if len(cb)<279 or not np.isclose(cb[272,2],.025):continue
        basis=cb[276:279,:3]
        if not np.allclose(basis@basis.T,np.eye(3),atol=.001):continue
        fy=np.linalg.norm(cb[269:272,1])
        fx=np.linalg.norm(cb[269:272,0])
        if not np.isclose(fx*w,fy*h,rtol=.001):continue
        fov=float(np.degrees(2*np.arctan(1/fy)))
        start=m['local_offset'];n=m['vertices']
        p=np.frombuffer(local,'<f4',n*3,start).reshape(-1,3)
        ix=np.frombuffer(local,'<u4',m['indices'],start+12*n)
        for j in range(int(row['instances'])):
            k=int(row['off0'])//4+(int(row['first'])+j)*2
            if k>=len(a):continue
            idx=int(a[k])+int(row['first33'])
            if idx>=len(t):continue
            rec=t[idx]
            if rec.view('I')[0]!=0:continue
            q=rec[2:4].view('<u2').astype('f')/32767-1
            if abs(np.linalg.norm(q)-1)>.001:continue
            u=q[:3]
            v=((2*q[3]**2-1)*p+2*(p@u)[:,None]*u+2*q[3]*np.cross(u,p))*rec[1]
            v=(v+(rec[4:7]-cb[274,:3]))@basis.T
            if not np.isfinite(v).all():continue
            x,y,d=v.T
            ok=(d>.025)&(np.abs(x*fx)<d)&(np.abs(y*fy)<d)
            if ok.sum()<8:continue
            X=np.clip(((x[ok]*fx/d[ok]+1)*w/2).astype(int),0,w-1)
            Y=np.clip(((1-y[ok]*fy/d[ok])*h/2).astype(int),0,h-1)
            err=np.abs(depth[Y,X]*d[ok]/.025-1)
            good=int((err<.005).sum())
            key=(record['mesh'],idx)
            accepted=good>=8 and good>=len(err)*.03 and key not in seen and nv+n<4500000 and tri+len(ix)<12000000
            log.append([record['seq'],idx,n,len(err),good,accepted])
            if accepted:
                seen.add(key);verts.append(v.astype('<f4'));indices.append(ix+nv);nv+=n;tri+=len(ix)
    (out/'placement.json').write_text(json.dumps(dict(fov=fov,instances=len(verts),triangles=tri//3,tests=log)))
    print('FOV',fov,'instances',len(verts),'triangles',tri//3,'tested',len(log))
    if not verts:return None
    return fov,struct.pack('<II',nv,tri)+np.concatenate(verts).tobytes()+np.concatenate(indices).tobytes()
