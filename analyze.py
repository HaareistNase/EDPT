"""Run with python analyze.py <Elite directory>. No external dependencies."""
from pathlib import Path
import sys
from statistics import mean, median
from math import ceil

def blocks(file):
    rows = []
    if not file.exists():
        return
    for line in file.read_text().splitlines():
        fields = line.split('\t')
        if fields[0] == "qpc":
            if rows:
                yield rows
            keys, rows = fields, []
        elif len(fields) == len(keys):
            rows.append({k: float(v) for k,v in zip(keys,fields) if v != 'NA'})
    if rows:
        yield rows

def analyze(rows, gpu):
    if rows[0]['native']:
        native = [r['frame_ms'] for r in rows if r['valid']]
        if native:
            print("DX11",len(native),"valid, mean ms",round(mean(native),3))
        return
    valid = [r for r in rows if r['valid']]
    checks = [r for i,r in enumerate(rows) if i%50==0 and r['valid'] and r['hdr_diff_pixels']>=0]
    diff = sum(r['hdr_diff_pixels'] for r in checks)
    print(f"DX12 {len(valid)}/600 valid, HDR pairs {len(checks)}/12, differing pixels {diff:.0f}")
    groups={77:[],78:[]}
    reasons=[]
    if len(rows)!=600 or len(valid)!=600:
        reasons.append('incomplete capture')
    if len(checks)!=12 or diff:
        reasons.append('HDR check missing or mismatch')
    if len({r['flags'] for r in rows})!=1:
        reasons.append('light modes changed')
    if any((r['path'],r['block'],r['warmup'])!=((77,78,78,77)[i//50%4],i//50+1,int(i%50<5)) for i,r in enumerate(rows)):
        reasons.append('unexpected schedule')
    for r in valid:
        if r['warmup'] or r['path'] not in groups:
            continue
        d=gpu.get(r['qpc'])
        if d and all(r[k]==d[k] for k in ('vertices','lights','flags')):
            r['dx12_ms']=d['copy_ms']+d['as_ms']+d['trace_ms']
            r['trace_ms']=d['trace_ms']
            r['as_ms']=d['as_ms']
            r['copy_ms']=d['copy_ms']
        r['material_cpu']=r['capture_cpu']+r['bake_cpu']
        r['signal_flush']=r['signal_cpu']+r['flush_cpu']
        r['record_ms']=r['record_us']/1000
        r['requested']=r['texels']+r['cached_texels']
        r['hit_pct']=100*r['cached_texels']/max(1,r['requested'])
        groups[r['path']].append(r)
    a,b=groups.values()
    print('Measured frames',len(a),len(b))
    print('Resolution',int(rows[0]['width']),'x',int(rows[0]['height']))
    for path,g in groups.items():
        print(f'Path{path} AS reuse',sum(int(r['as_reused']) for r in g),'/',len(g))
    for row in checks:
        if 'as_state' in row:
            print('Block %d ground=%d AS=%d dirty rows=%d triangle=%d draw=%d kind=%d VS=%08x PS=%08x' %
                  tuple(int(row[k]) for k in ('block','ground','as_state','dirty_rows','triangle1','draw1','kind','vs_tag','ps_tag')))
    if len({(r['width'],r['height']) for r in rows})!=1:
        reasons.append('resolution changed')
    if not a or not b:
        print('Incomplete comparison')
        return
    if len(a)!=270 or len(b)!=270 or any('dx12_ms' not in r for r in a+b):
        reasons.append('missing samples or DX12 timestamps')
    if not all(r['async_record'] for r in a+b):
        reasons.append('worker fallback or unexpected recording mode')
    def avg(group,k):
        return mean(r[k] for r in group)
    print('Metric                      Path77          Path78        B-A')
    def report(name,x,y):
        print(f'{name:20s}{x:16.4f}{y:16.4f}{y-x:+12.4f}')
    report('FPS',*[1000/avg(g,'frame_ms') for g in (a,b)])
    def percentile(group,q):
        return sorted(r['frame_ms'] for r in group)[ceil(q*len(group))-1]
    for q in (.50,.95,.99,1):
        x,y=(percentile(g,q) for g in (a,b))
        report(f'p{int(q*100)} frame ms',x,y)
        if q in (.95,.99) and y>x+max(1,.05*x):
            reasons.append(f'p{int(q*100)} regression')
    for limit in (1000/60,1000/30,50):
        x,y=(sum(r['frame_ms']>limit for r in g) for g in (a,b))
        report(f'frames >{limit:.2f}ms',x,y)
        if limit>=33 and y>x:
            reasons.append(f'more frames above {limit:.2f} ms')
    for path,g in groups.items():
        spikes=[i for i,r in enumerate(rows) if r['valid'] and r['path']==path
                and not r['warmup'] and r['frame_ms']>1000/30]
        gaps=[j-i for i,j in zip(spikes,spikes[1:]) if all(
            r['path']==path for r in rows[i:j])]
        if len(gaps)>=3:
            from collections import Counter
            gap,n=Counter(gaps).most_common(1)[0]
            print(f'Path{path} spike interval: {gap} frames ({n}/{len(gaps)} gaps)')
            if gap>1 and n>=.75*len(gaps):
                reasons.append(f'periodic spikes Path{path}')
    for k in ('frame_ms','vertices','lights','draws','bakes','texels','cached_texels','requested','hit_pct','material_cpu','signal_flush','retire_cpu','record_ms','join_cpu','submit_cpu','geometry_gpu','bridge_gpu','dx12_ms','copy_ms','as_ms','trace_ms'):
        if all(k in r for r in a+b):
            report(k,avg(a,k),avg(b,k))
    for cycle in range(3):
        x,y=([r for r in g if (r['block']-1)//4==cycle] for g in (a,b))
        if not x or not y:
            continue
        report(f'ABBA {cycle+1} frame ms',avg(x,'frame_ms'),avg(y,'frame_ms'))
        for k in ('draws','vertices','lights','requested'):
            u,v=avg(x,k),avg(y,k)
            if abs(u-v)>.05*max(1,u):
                reasons.append(f'cycle {cycle+1} {k} differs by >5%')
    if reasons:
        print('Review:',', '.join(reasons))
    else:
        print('Path78 FPS vs Path77: %+.2f%%' % ((avg(a,'frame_ms')/avg(b,'frame_ms')-1)*100))

if __name__=='__main__':
    root=Path(sys.argv[1])
    dx={r['qpc']:r for block in blocks(root/'EDPT-gpu78.tsv') for r in block if r['qpc']}
    logs=list(blocks(root/'EDPT-pipeline78.tsv'))
    if not logs:
        print('No completed pipeline log')
    for i,block in enumerate(logs,1):
        print('Run',i)
        analyze(block,dx)
