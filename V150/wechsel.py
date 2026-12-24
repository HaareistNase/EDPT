"""Explicit offline switch. No live process changes."""
import hashlib,sys,os,tempfile,subprocess,csv,shutil
from pathlib import Path
ROOT=Path(__file__).resolve().parent
GAME=Path(r'D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64')
BASE='9A24BBB7388FBA9C8EE224D2CB22FD80171BB8D8FE5474DC4485ED17D073C260'
TEST='3F3718BE98633F533F19AFD49164D2FC9761385771AC140D6EDE4E9E6A0B1113'
V147='8C55CA656F0B7610BDC770FEF890DC1A08C474EC7A7009BE28B5D875FB2D70AC'
V144='38890E171C068AA2754332896DDA27E6046DF8DCBF8FAF3917689B3CD51CA101'
def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest().upper()
def require(ok,why):
    if not ok:raise RuntimeError(why)
def switch(game,mode):
    active=game/'dxgi.dll'
    orig=game/'dxgi.dll.EDPT712.bak'
    current=digest(active)
    target,test={
        'test':(TEST,ROOT/'EDPT150.testbin'),
        'v147':(V147,ROOT.parent/'V147'/'EDPTsky.testbin'),
        'v144':(V144,ROOT.parent/'V144'/'EDPT144.testbin'),
        'restore':(BASE,orig)
    }[mode]
    if current==target:
        print('Bereits aktiv',mode);return
    require(current in ((BASE,V144,V147) if mode=='test' else (TEST,)), 'Unerwartete aktive DLL. Kein Wechsel.')
    require(digest(test)==target,'Zieldatei defekt')
    require(digest(orig)==BASE,'Sicherung fehlt oder falsche Version')
    expected=current
    with tempfile.NamedTemporaryFile(dir=game,delete=False) as out:
        temp=Path(out.name)
        out.write((orig if mode=="restore" else test).read_bytes())
    try:
        require(digest(temp)==target and digest(active)==expected,'Pruefsummenfehler')
        os.replace(temp,active)
        require(digest(active)==target,'Wechsel fehlgeschlagen')
    finally:temp.unlink(missing_ok=True)
    print('Aktiv', mode,target)
if __name__=='__main__':
    require(sys.argv[1:] in (['test'],['restore'],['v147'],['v144']),'test / restore / v147 / v144')
    rows=subprocess.check_output([str(Path(os.environ['SystemRoot'])/'System32/tasklist.exe'),'/fo','csv','/nh']).decode('mbcs',errors='replace')
    names=[r[0].lower() for r in csv.reader(rows.splitlines()) if r]
    require(len(names)>3 and 'elitedangerous64.exe' not in names,'Spiel zuerst beenden oder Prozessliste pruefen')
    switch(GAME,sys.argv[1])

