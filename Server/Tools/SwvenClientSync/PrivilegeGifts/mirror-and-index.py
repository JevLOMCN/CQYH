from pathlib import Path
import csv,json,hashlib
r=Path(r'D:\1.05\compat-audit-20261211\privilege-align');src=Path(r'D:\1.05\releases\ws-release-20261201-v2\runtime\bin\commonconfig\setting');repo=Path(r'D:\1.05\1.05CQYH\CQYH\Server\NewServer\bin\commonconfig\setting')
def load(p):
 b=p.read_bytes();enc='utf16' if b.startswith(b'\xff\xfe') else 'utf-8-sig';return b.decode(enc),enc
# Mirror only one item row, one appended aura and the owned reward file.
for name,key,identifier in [('item.txt','ID','1500898'),('aura.txt','TemplateID','2529')]:
 text,enc=load(repo/name);new,nenc=load(r/name);h=text.splitlines()[0].split('\t');nh=new.splitlines()[0].split('\t');assert h==nh;idx=h.index(key);lines=text.splitlines(keepends=True);matches=[x for x in new.splitlines(keepends=True) if len(x.rstrip('\r\n').split('\t'))==len(h) and x.rstrip('\r\n').split('\t')[idx]==identifier];assert len(matches)==1;hits=[i for i,x in enumerate(lines) if len(x.rstrip('\r\n').split('\t'))==len(h) and x.rstrip('\r\n').split('\t')[idx]==identifier];assert len(hits)<=1
 if hits:lines[hits[0]]=matches[0]
 else:lines.append(matches[0])
 (repo/name).write_bytes(''.join(lines).encode(enc))
(repo/'ws_privilege_rewards.txt').write_bytes((r/'ws_privilege_rewards.txt').read_bytes())
# Detailed deliverability index: materials are not consumable gift boxes.
audit=json.loads((r/'AUDIT.json').read_text('utf8'));ids=sorted({x['item'] for x in audit['rewards']});native={1500893:'8 x healing packs383 + 2 x meditation91184',1500894:'100 current-class stones + 2 x meditation91184; prior explicit user requirement',1500895:'80201 + 80202 + 80206 + 2 x meditation91184',1500896:'1..2 level1 primary-stat stones, random five stats + 2 x meditation91184',1500897:'1 random level37 Zuma jewelry; native IDs only, no night-training variants',1500898:'100000 silver via native AddMoney; money-cap failure retains package',1410104:'title147 until actual privilege expiry; otherwise seven days',91184:'real saved aura2527,500EXP/9s,7200000ms',91211:'real saved aura2529,1250EXP/9s,7200000ms',1600016:'native AddExp5000000'}
audit['reward_item_checks']=[{'id':i,'path':native.get(i,'existing material/equipment enhancement usage; not a gift-box opener'),'gui_verified':False} for i in ids];audit['nested_healing_pack383']='existing lsybao -> six 353, reserves six bag slots';audit['legacy_silver_pack1500892']='existing YinBiJYB15W -> 150000 silver; preserved';audit['claim_protocol']='new218 -> old216, period1/2 slot0..27';audit['entitlement']='outbound current/previous7->10 only, no saved data mutation';(r/'AUDIT.json').write_text(json.dumps(audit,ensure_ascii=False,indent=2),encoding='utf8')