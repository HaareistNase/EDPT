"""Explicit offline switch. No live process changes."""
import hashlib,sys,os,tempfile,subprocess,csv,shutil
from pathlib import Path
ROOT=Path(__file__).resolve().parent
GAME=Path(r'D:\Games\Steam\steamapps\common\Elite Dangerous\Products\elite-dangerous-odyssey-64')
BASE='9A24BBB7388FBA9C8EE224D2CB22FD80171BB8D8FE5474DC4485ED17D073C260'
V166A='0EBB92F6F0BA6FFB087E073034450CD108C7D21FD6B1147B5001E282908C37B2'
TEST='A72BEDAD3B223332CED7FE27BE2C378CCAFA6932359FCABA5B24F48D61383FFC'
V171='FE0E88C94C60AAC88E5A109C4805E90833EC68586D48B9B88F4F857DDA968176'
V168='02B1CBFA14F16CA44FEF65F90E8A38E9E0CA42D423A16B74111AEDDC098E4FDA'
V166C='564D194CBCBA046898C3482E3E741B912A1B9E16E75FB6D710EE3769C54AA706'
V166B='84D1BFFD88020BE9F6FB5637C679A6D4A31F2C221DBA0EE83D020EAD665878C3'
V165='D1F692CD88A319110B512607EECCC9FEC671F655EF528EAAB15536E9059481D7'
V164='E1A4F9DDB840794A9F8A0C35B892010D7A9D6AEF24DD3FEB306E5EC897556171'
V163='1D243A5DA58E2E2EDEA26E1E84F1E3FB279E8F0FD1C66D3A5F809A2D65C075A3'
V162='6CCB421EA7D725FFC63C508974A42933520CD66ADB6D3037D9A362E12A0E9B28'
V161='753C04EA05D352FE48ACB52AA1D2C194036C3850455CD546CD2E35FCF1CB8BE2'
V160='B6F4043AB46F0D6B1CB8D2B56C12B92D01493438E0BE638E7BBF0CB4D109E0C0'
V152='3F3718BE98633F533F19AFD49164D2FC9761385771AC140D6EDE4E9E6A0B1113'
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
        'test':(TEST,ROOT/'EDPT172.testbin'),
        'v171':(V171,ROOT.parent/'V171'/'EDPT169.testbin'),
        'v168':(V168,ROOT.parent/'V168'/'EDPT167.testbin'),
        'v166c':(V166C,ROOT.parent/'V166C'/'EDPT166C.testbin'),
        'v166b':(V166B,ROOT.parent/'V166B'/'EDPT166.testbin'),
        'v166':(V166A,ROOT.parent/'V166'/'EDPT166.testbin'),
        'v165':(V165,ROOT.parent/'V165'/'EDPT165.testbin'),
        'v164':(V164,ROOT.parent/'V164'/'EDPT164.testbin'),
        'v163':(V163,ROOT.parent/'V163'/'EDPT163.testbin'),
        'v162':(V162,ROOT.parent/'V162'/'EDPT162.testbin'),
        'v152':(V152,ROOT.parent/'V150'/'EDPT150.testbin'),
        'v147':(V147,ROOT.parent/'V147'/'EDPTsky.testbin'),
        'v144':(V144,ROOT.parent/'V144'/'EDPT144.testbin'),
        'restore':(BASE,orig)
    }[mode]
    if current==target:
        print('Bereits aktiv',mode);return
    require(current in ((BASE,V144,V147,V152,V160,V161,V162,V163,V164,V165,V166A,V166B,V166C,V168,V171) if mode=='test' else (TEST,)), 'Unerwartete aktive DLL. Kein Wechsel.')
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
    require(sys.argv[1:] in (['test'],['restore'],['v171'],['v168'],['v166c'],['v166b'],['v166'],['v165'],['v164'],['v163'],['v162'],['v152'],['v147'],['v144']),'test / restore / v171 / v168 / v166c / v166b / v166 / v165 / v164 / v163 / v162 / v152 / v147 / v144')
    rows=subprocess.check_output([str(Path(os.environ['SystemRoot'])/'System32/tasklist.exe'),'/fo','csv','/nh']).decode('mbcs',errors='replace')
    names=[r[0].lower() for r in csv.reader(rows.splitlines()) if r]
    require(len(names)>3 and 'elitedangerous64.exe' not in names,'Spiel zuerst beenden oder Prozessliste pruefen')
    switch(GAME,sys.argv[1])
