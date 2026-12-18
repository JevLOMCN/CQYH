"""Stage/deploy clone X2: user-defined bases and +10s per rank."""
from pathlib import Path
import datetime,hashlib,json,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import ws_settings_sync as crypto
root=Path(r'D:\1.05\compat-audit-20261127')
target=Path(r'D:\1.05\server-runtime-ws\bin\commonconfig\setting\spell_var.txt')
raw=target.read_bytes();text,encoding=crypto.decode_text(raw);lines=text.splitlines(keepends=True)
headers=lines[0].rstrip('\r\n').split('\t');changes=[]
for i,line in enumerate(lines[1:],1):
    fields=line.rstrip('\r\n').split('\t')
    if fields[0]!='3212':continue
    rune,level=int(fields[1]),int(fields[2]);assert rune in (0,1,2) and 0<=level<=3
    column=next(headers.index('Value'+str(j)) for j in range(1,13) if fields[headers.index('Variable'+str(j))]=='X2')
    before=int(fields[column]);after=(60 if rune==1 else 30)+10*level
    assert before in ((7 if rune==1 else 5)+level,(60 if rune==1 else 30)+level,after)
    fields[column]=str(after);ending=line[len(line.rstrip('\r\n')):]
    lines[i]='\t'.join(fields)+ending
    changes.append({'rune':rune,'level':level,'before':before,'after':after})
assert len(changes)==12
candidate=root/'clone-lifetime-candidate-20261129.txt';candidate.write_bytes(''.join(lines).encode(encoding))
backup=root/('clone-lifetime-backup-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S')+'.txt');backup.write_bytes(raw)
if '--deploy' in sys.argv:target.write_bytes(candidate.read_bytes())
report={'target':str(target),'candidate':str(candidate),'backup':str(backup),'changes':changes,
        'sha256':hashlib.sha256(candidate.read_bytes()).hexdigest(),'deployed':'--deploy' in sys.argv,
        'source':'User specified base30s/nightmare60s and +10s/rank; damage and MP unchanged'}
(root/'clone-lifetime-deployment-20261129.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps(report,ensure_ascii=True))
