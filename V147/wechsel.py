"""Explicit offline switch. No live process changes."""
import hashlib,sys,os,tempfile,subprocess,csv,shutil
from pathlib import Path
ROOT=Path(__file__).resolve().parent
GAME=Path(r'D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64')
BASE='9A24BBB7388FBA9C8EE224D2CB22FD80171BB8D8FE5474DC4485ED17D073C260'
OLD='9FE1ABCCBE3B28D9B67E8B5D72AAE7F21A429AB53A20A2D8D21894AC39FA08AD'
TEST='8C55CA656F0B7610BDC770FEF890DC1A08C474EC7A7009BE28B5D875FB2D70AC'
V144='38890E171C068AA2754332896DDA27E6046DF8DCBF8FAF3917689B3CD51CA101'
V140='340F64BF0A743B27141340F01D76F433903F7272172E8BF73CE2DD8CB6E83EC7'
V121='5F823B101C5C80D7E888CFD1DFFA6FB04D39203000470F081DEF383755302E8C'
V120='A2075D38B591A5434EC90843C4A563496E69FCBFBE12026A9B5C5020196485BC'
V110='E9A087463E3693C258622C94F4071F3A71A593DC068BE95453679B0AA8B70807'
V109='E20F2932319B3BCC87BD6D4FD6A39B26CD79F908C4204B50E0261F64382DA924'
V107='98025B7743A752A984D04BC67783BFE2C68B5B2C954E864B0B7C5D5C05A68332'
V106='B996C760D4A5FB656CF9029FF152561F295019A8CE704F612D58510502162E14'
V105='4BB0B55AA3FB6378BC36B83F0BD96BD2DFEE0A95CE1A54DFE633C7DC872A8DF6'
V103='F6424C07F6ACF5C9CBA27AE61EDD6F9FF44E5251483375CD1BBABE7B3E8C46DB'
V102='281723240B470503DE43C70AF929E2E5ADAE48EC626D56492749FDD3B8E7E176'
V101='1D3AE575E2B7F4E6E72A5A8BA00A172D0932D31CA13297E3D63EB4E2DD596220'
V100='FA50C4C850BC919F928F6B365E0F4010D3B8BCE69F6A6803EB53AF98C8F6FA37'
V99='5D7629820DAAA371A6F24E94082558D2D6234C9BA4D8630BCE7D2ACDE16C704C'
V98='3631AEC25C20D504E1653695921219231CDC56FB52192CCDF2BADBD508D45544'
def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest().upper()
def require(ok,why):
    if not ok:raise RuntimeError(why)
def switch(game,mode):
    enable=mode=='test'
    active=game/'dxgi.dll'
    orig=game/'dxgi.dll.EDPT712.bak'
    test=ROOT/'EDPTsky.testbin'
    current=digest(active)
    expected,target=(BASE,TEST) if enable else (TEST,BASE)
    if enable and current in (OLD,V98,V99,V100,V101,V102,V103,V105,V106,V107,V109,V110,V120,V121,V140,V144):expected=current
    if mode=='v144':
        expected,target=TEST,V144
        test=ROOT.parent/'V144'/'EDPT144.testbin'
    if mode=='v143':
        expected,target=TEST,V140
        test=ROOT.parent/'V140'/'EDPT140.testbin'
    if mode=='v13':
        expected,target=TEST,V121
        test=ROOT.parent/'V121'/'EDPT121.testbin'
    if mode=='v12':
        expected,target=TEST,V120
        test=ROOT.parent/'V120'/'EDPT120.testbin'
    if mode=='v11':
        expected,target=TEST,V110
        test=ROOT.parent/'V110'/'EDPT110.testbin'
    if current==target:
        print('Bereits aktiv',target);return
    require(current==expected,'Unbekannte DLL. Kein Wechsel.')
    if enable or mode in ('v11','v12','v13','v143','v144'):
        require(digest(test)==target,'Testdatei defekt')
        if current==BASE and not orig.exists():
            with active.open('rb') as src,orig.open('xb') as out:shutil.copyfileobj(src,out)
    require(digest(orig)==BASE,'Sicherung fehlt oder falsche Version')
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
    require(sys.argv[1:] in (['test'],['restore'],['v11'],['v12'],['v13'],['v143'],['v144']),'test / restore')
    rows=subprocess.check_output([str(Path(os.environ['SystemRoot'])/'System32/tasklist.exe'),'/fo','csv','/nh']).decode('mbcs',errors='replace')
    names=[r[0].lower() for r in csv.reader(rows.splitlines()) if r]
    require(len(names)>3 and 'elitedangerous64.exe' not in names,'Spiel zuerst beenden oder Prozessliste pruefen')
    switch(GAME,sys.argv[1])

