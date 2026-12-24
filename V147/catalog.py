"""Inventory of the captured triangle ranges. Buffer IDs are frame-local."""
import csv,json
import numpy as np

def catalog(folder,out,rows,group):
    with (folder/'streams.csv').open() as f:
        info={int(r['id']):r for r in csv.DictReader(f) if r['saved']=='1'}
    buffers={}
    for key,r in info.items():
        p=folder/f'{key}.buf'
        if p.stat().st_size==int(r['bytes']):
            buffers[key]=np.memmap(p,mode='r',dtype='u1')
    meshes={}
    draws=[]
    for row in rows:
        if int(row['group'])!=group or not group or row['topology']!='4':continue
        r={k:int(row[k]) for k in row if k not in ('vpW','vpH')}
        key=tuple(r[k] for k in ('api','vb0','vb1','stride0','stride1','off0','off1','ib','io','ifmt','layout','start','base','count'))
        if key not in meshes:
            m={'id':len(meshes),'seq':r['seq'],'valid':False}
            meshes[key]=m
            if r['api'] in (1,3):
                size={57:2,42:4}.get(r['ifmt'])
                ib=buffers.get(r['ib'])
                if size and ib is not None and r['count'] and r['io']+(r['start']+r['count'])*size<=len(ib):
                    idx=np.frombuffer(ib,dtype='<u'+str(size),offset=r['io']+size*r['start'],count=r['count'])
                    m.update(lo=int(idx.min())+r['base'],hi=int(idx.max())+r['base'])
            elif r['count']:m.update(lo=r['start'],hi=r['start']+r['count']-1)
            if 'lo' in m:
                for slot in ('1','0'):
                    stride,offset,keyvb=r['stride'+slot],r['off'+slot],r['vb'+slot]
                    if stride>=12 and keyvb in buffers and m['lo']>=0 and offset+stride*(1+m['hi'])<=len(buffers[keyvb]):
                        m.update(valid=True,slot=slot,stride=stride,buffer=keyvb,offset=offset+m['lo']*stride)
                        break
        m=meshes[key]
        inst=info.get(r['vs33'])
        valid=bool(inst and int(inst['stride']) and (r['first33']+r['first']+r['instances'])*int(inst['stride'])<=int(inst['bytes']))
        draws.append(dict(seq=r['seq'],mesh=m['id'],vs=r['vs'],ps=r['ps'],instances=r['instances'],vs33_range=valid))
    data=dict(buffers=len(buffers),valid_ranges=sum(m['valid'] for m in meshes.values()),meshes=list(meshes.values()),draws=draws)
    (out/'geometry.json').write_text(json.dumps(data,indent=2))
    print(len(buffers),'Puffer,',data['valid_ranges'],'von',len(meshes),'Geometriebereichen innerhalb der Puffergrenzen')
