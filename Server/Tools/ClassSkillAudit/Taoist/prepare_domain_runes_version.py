"""Create an isolated next-version TU without mutating the frozen public module."""
from pathlib import Path
import hashlib,json
BASE=Path(__file__).resolve().parent;REPO=BASE.parents[3]
source=REPO/'Server/NewServer/src/gameworld/object/taoist_skills.cpp'
frozen=json.loads((BASE/'CURRENT_RUNTIME_HANDOFF.json').read_text(encoding='utf-8'))['files']
expected=next(v for k,v in frozen.items() if k.replace('\\','/').endswith('/object/taoist_skills.cpp'))
assert hashlib.sha256(source.read_bytes()).hexdigest()==expected,'Frozen module changed; rebase explicitly'
text=source.read_text(encoding='utf-8');impl=(BASE/'domain_runes_policy.inc').read_text(encoding='utf-8')+'\n'+(BASE/'domain_runes_impl.inc').read_text(encoding='utf-8')
text=text.replace('#include "taoist_skills.h"','#include "taoist_skills.h"\n#include "message_handler.h"',1)
text=text.replace('void BeforeApplyDamage(CBullet* bullet)',impl+'\nvoid BeforeApplyDamage(CBullet* bullet)',1)
text=text.replace('void BeforeApplyDamage(CBullet* bullet)\n{','void BeforeApplyDamage(CBullet* bullet)\n{\n    DomainRuneBeforeDamage(bullet);',1)
text=text.replace('void AfterDamage(CBullet* bullet)\n{','void AfterDamage(CBullet* bullet)\n{\n    DomainRuneAfterDamage(bullet);',1)
text=text.replace('void AddHolyDamage(CBullet* bullet)\n{','void AddHolyDamage(CBullet* bullet)\n{\n    DomainRuneDamage(bullet);',1)
out=BASE/'domain-runes-version';out.mkdir(exist_ok=True)
(out/'taoist_skills.cpp').write_text(text,encoding='utf-8')
print(out)
