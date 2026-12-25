"""Read only local diagnostic records. Pair by run and request, not by line number."""
import csv,struct,sys
from pathlib import Path
import numpy as np

def records(path):
    with path.open('rb') as f:
        while head:=f.read(20):
            if len(head)!=20:return
            run,req,n=struct.unpack('<QQI',head)
            if n>2097148:raise ValueError('invalid length')
            cam=f.read(64)
            raw=f.read(n)
            if len(raw)<n or len(cam)<64:return
            yield str(run),str(req),np.frombuffer(cam,'<f4'),raw

def read(path,width):
    with open(path,newline='') as f:
        for row in csv.reader(f):
            if len(row)==width:yield tuple(row[:2]),np.array(row[2:],float)

def report(path):
    frames=list(records(path))
    meta=dict(read('Licht178.csv',12))
    gpu=dict(read('GPU178.csv',31))
    paired=[(i,meta[run,req],gpu[run,req],cam) for i,(run,req,cam,_) in enumerate(frames)
            if (run,req) in meta and (run,req) in gpu]
    print('Bilder / zugeordnet',len(frames),len(paired))
    if len(paired)<2:return
    idx,lights,values,cams=map(np.asarray,zip(*paired))
    if not np.isfinite(values).all():raise ValueError('nonfinite readings')
    still=(np.abs(np.diff(cams,axis=0)).max(1)<.0001)&(np.diff(idx)==1)
    print('Paare bei ruhiger Kamera',still.sum())
    print('Min/Max Rohpunkte, Punkte, Spots, nahe Punkte, nahe Spots, P-Gain, S-Gain')
    for op in (np.min,np.max):print(op(lights[:,[1,4,5,6,7,8,9]],axis=0))
    if not still.any():return
    for z,label in enumerate(('Rippen','Unteres Bild','Gesamt')):
        a=values[:,2+9*z:11+9*z]
        delta=np.diff(a,axis=0)
        i=int(np.argmax(np.where(still,abs(delta[:,8]),-1)))
        print(label,'groesster RR-Sprung, Bilder',idx[i],idx[i+1])
        print('Punkt Spot HUD Emission Basis Indirekt Diffus VorRR NachRR')
        for row in a[i:i+2]:print(' '.join('%.6g'%x for x in row))
        print('Punkte/Spots und Gain',lights[i:i+2,[4,5,8,9]])
if __name__=='__main__':report(Path(sys.argv[1] if len(sys.argv)>1 else 'Licht178.bin'))
