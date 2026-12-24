import csv,struct,numpy as np,sys
from pathlib import Path
import lights166
sys.path.insert(0,'../V147')
import lamps
root=Path('D:/Games/Steam/steamapps/common/Elite Dangerous/Products/elite-dangerous-odyssey-64/edpt-full-v140/16544_37366_4556296')
out=bytearray()
for row in csv.DictReader((root/'draws.csv').open()):
 stride={0xc6e6e419da9f6fad:48,0x50364c9d994141d5:112,0x3d8442d2fc1dcadd:48,0x81812ef97fb4a361:32,0x70e6fca6cf692d2a:32}.get(int(row['ps']))
 if not stride:continue
 prefix='light-'+str(int(row['seq']))+'-'
 vb=root/(prefix+'instances.bin') if stride==32 else next(root.glob(prefix+'vs-t0-*.bin'),None)
 cb=next(root.glob(prefix+'vs-b2-*.bin'),None)
 if not vb or not vb.exists() or not cb:continue
 start=0 if stride==32 else (int(vb.stem.split('-')[-2])+int(row['first']))*stride
 n=int(row['instances']);o=int(cb.stem.split('-')[-2])*16
 block=vb.read_bytes()[start:start+n*stride]
 if len(block)==n*stride:out+=struct.pack('<II',stride,n)+cb.read_bytes()[o:o+224]+block
data=lights166.decode(out)
for subset,ref in [(data[data[:,11]==0,:8],lamps.load(root)),(data[data[:,11]>0],lamps.spots(root))]:
 print(len(subset),len(ref));np.testing.assert_allclose(subset,ref,atol=.00001)
Path('verify/volumes.bin').write_bytes(out)
