"""Decode the 40-byte Cobra position streams in local space only."""
import numpy as np
from pathlib import Path
import json
KNOWN={0x1bc4d64051efdef,0x28d1b2fd91879aa8,0x2778ca603b194db9,0x4b621c3d293a069c,
       0x546890afbe934d6f,0x1393c4a69e90b3f7,0xa89938ef767c26be,0xfabc4c3582ecc7d8}
def positions(words):
    u=words.view('<u2').reshape(-1,20)
    x,y=words[:,0].astype('i8'),words[:,1].astype('i8')
    mode=(words[:,2]>>24)&127
    if np.any((mode>19)&(mode!=64)):return
    xyz=np.expm1(u[:,3:4]*(np.log(2)*16/65535))*(u[:,:3]*(2/65535)-1)
    use=mode!=64
    m=mode[use,None].astype('i8')
    packed=np.column_stack([x&2097151,(x>>21)|((y&1023)<<11),(y>>10)&2097151])
    xyz[use]=packed[use]/((1<<(20-m))-1)-(1<<m)
    return xyz.astype('<f4')

def extract(folder,out,rows):
    data=json.loads((out/'geometry.json').read_text())
    buffers={}
    def buf(i):
        if i not in buffers:buffers[i]=np.memmap(folder/f'{i}.buf','u1','r')
        return buffers[i]
    counts=[0,0,0]
    with (out/'local.mesh').open('wb') as f:
        for m in data['meshes']:
            if not m['valid'] or m['slot']!='1' or m['stride']!=40:continue
            r=rows[m['seq']-1]
            if int(r['vs']) not in KNOWN or r['api'] not in ('1','3'):continue
            size={57:2,42:4}[int(r['ifmt'])]
            idx=np.frombuffer(buf(int(r['ib'])),'<u'+str(size),int(r['count']),int(r['io'])+int(r['start'])*size)
            if len(idx)%3 or len(idx)>5000000:continue
            ids,compact=np.unique(idx,return_inverse=True)
            words=np.frombuffer(buf(m['buffer']),'<u4',(m['hi']-m['lo']+1)*10,m['offset']).reshape(-1,10)[ids-ids[0]]
            xyz=positions(words)
            if xyz is None:continue
            m.update(local_offset=f.tell(),vertices=len(ids),indices=len(idx),minimum=xyz.min(0).tolist(),maximum=xyz.max(0).tolist())
            f.write(xyz.tobytes());f.write(compact.astype('<u4').tobytes())
            counts[0]+=1;counts[1]+=len(ids);counts[2]+=len(idx)//3
    data['local_counts']=counts
    (out/'geometry.json').write_text(json.dumps(data,indent=2))
    print(*counts,'lokale Meshes / Vertices / Dreiecke')
