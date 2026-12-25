from timing190 import measure

q=[0]*25
q[24]=100
for i in range(2,21):q[i]=100+i*10
q[23]=1
q[21:23]=[172,176]
r=measure(q,165,305,1000)
assert r['Present']==10 and r['Pause_Present']==5
assert r['Waitable_in_NachPresent']==4 and r['Pause_NachPresent']==10
assert r['Pause']==sum(x for k,x in r.items() if k.startswith('Pause_'))
assert measure(q,301,305,1000)['Pause_Ankunft']==4
q[23]=2
assert 'Present' not in measure(q,165,305,1000)
print('V190 partial intervals, waitable subset and multiple presents PASS')
