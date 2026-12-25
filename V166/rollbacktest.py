import wechsel as w,shutil,tempfile
from pathlib import Path
w.ROOT=Path.cwd()
if not (w.ROOT.parent/'V150/EDPT150.testbin').exists():w.ROOT=Path('E:/KI/EDPT/DOT/V174')
with tempfile.TemporaryDirectory() as tmp:
 d=Path(tmp)
 orig=w.GAME/'dxgi.dll.EDPT712.bak'
 shutil.copyfile(orig,d/orig.name)
 shutil.copyfile(w.ROOT.parent/'V165/EDPT165.testbin',d/'dxgi.dll')
 for mode in ('test','v171','test','v168','test','v166c','test','v166b','test','v165','test','v164','test','v163','test','v162','test','v152','test','restore'):w.switch(d,mode)
 print('active module',w.digest(w.GAME/'dxgi.dll'))
