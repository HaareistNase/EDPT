from pathlib import Path
import numpy as np,subprocess,sys,os
root=Path(__file__).resolve().parent
os.chdir(root)
def run(name):
 label=name
 exact=name.startswith("exact-")
 if exact:name=name[6:]
 env={k:v for k,v in os.environ.items() if not k.startswith('EDPT_')}
 keys='STATIC188 COMPACT191 GPU199 ADAPTIVE193 FAST_BUILD189 REBUILD188 WORLD_PASSES LIVE_TAGS198 CAPTURE188'.split()
 for key in keys:env['EDPT_'+key]='1'
 if exact:
  del env['EDPT_LIVE_TAGS198']
  env['EDPT_COLD204']='1'
 for key in name.split('+'):
  if key not in ('base','old'):env['EDPT_'+key+'204']='1'
 env['EDPT_LAMPS204']=str(root/'verify/lamps204.bin')
 env['EDPT_CLIENT204']=str(root/'verify/benchfixed.exe')
 cwd=root if name!='old' else root/'reference'
 # Using the reference executable and its shaders in the V203 directory
 name=label
 with open('test-'+name+'.txt','w') as f:
  result=subprocess.run([sys.executable,'-B','-u',str(cwd/'sync.py'),'--scene','hangar','--test','--lamps178','0','0'],cwd=cwd,env=env,stdout=f,stderr=subprocess.STDOUT,timeout=160)
 if result.returncode or 'IPC replay passed' not in Path('test-'+name+'.txt').read_text(errors='ignore'):raise RuntimeError(name)
 t=np.loadtxt(cwd/'times204.csv',delimiter=',')
 assert len(t)==24
 np.savetxt(name+'.csv',t,delimiter=',')
 im=np.fromfile(cwd/'verify/compare188.raw',np.uint8).reshape(-1,4)
 np.save(name+'.npy',im)
 print(name,np.median(t[5:],axis=0).round(2),flush=True)
if __name__=='__main__':
 for name in sys.argv[1:] or ['old','base','DI','CB','SLICES','ASYNC','BUDGET','DI+CB+SLICES+ASYNC+BUDGET','exact-old','exact-DI+CB+SLICES+ASYNC+BUDGET']:
  run(name)
