from pathlib import Path
import numpy as np
variants=['old','base','DI','CB','SLICES','ASYNC','BUDGET','DI+CB+SLICES+ASYNC+BUDGET','SLICES+ASYNC+BUDGET']
print('Variante;Licht;Worker;GPU;DXR;NGX;RGB-MAE;RGB-P99;AlphaDiff')
variants.append('BUDGET+DI+CB+SLICES+ASYNC')
for prefix in ('','exact-'):
 ref=Path(prefix+'old.npy')
 if not ref.exists():continue
 old=np.load(ref,mmap_mode='r')
 for v in variants:
  p=Path(prefix+v+'.npy')
  if not p.exists():continue
  a=np.load(p,mmap_mode='r')
  t=np.loadtxt(p.with_suffix('.csv'),delimiter=',')
  err=np.abs(a[:,:3].astype('i2')-old[:,:3])
  print(p.stem,*np.median(t[5:,:],axis=0)[[0,2,3,6,7]].round(2),round(err.mean(),3),np.percentile(err,99),np.count_nonzero(a[:,3]!=old[:,3]),sep=';')
