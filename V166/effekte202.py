"""Paired GPU timestamps, milliseconds. Each row uses one unmodified input."""
from pathlib import Path
import csv,statistics,sys

names=['Volumetrisches Licht','Umgebungsverdeckung','Punkt- und Spotlichtschatten',
       'Diffuse indirekte Pfade','Reflexionspfade','Alle indirekten Pfade']

def report(path):
    with path.open(newline='') as f:
        rows=[list(map(float,r)) for r in list(csv.reader(f))[1:] if len(r)==10]
    if len(rows)<14:return
    median=statistics.median
    ref=median(r[3] for r in rows)
    out=[f'14 identische Bildpaare je Test | DXR Referenz Median {ref:.2f} ms',
         'Positive Differenz = eingesparte GPU-Zeit bei abgeschaltetem Effekt.',
         'Differenzen pro Frame berechnet. Ergebnisse nicht addieren.']
    for i,name in enumerate(names):
        diffs=[r[3]-r[4+i] for r in rows]
        m=median(diffs)
        mad=median(abs(x-m) for x in diffs)
        out.append(f'{name}: {m:+.2f} ms | MAD {mad:.2f} | schneller {sum(x>0 for x in diffs)}/14')
    text='\n'.join(out)
    path.with_suffix('.txt').write_text(text+'\n',encoding='utf-8')
    return text

if __name__=='__main__':
    print(report(Path(sys.argv[1])) or 'Messung noch nicht vollstaendig')
