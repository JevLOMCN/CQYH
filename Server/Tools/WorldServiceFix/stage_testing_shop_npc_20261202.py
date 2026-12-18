"""Stage the requested test gifts, paired medicine prices, and stationary quest NPC."""
from pathlib import Path
import csv, io, json, hashlib, sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import ws_settings_sync as crypto

BASE=Path('D:/1.05/releases/CQYH-Server-Minimal-20261202/runtime/bin/commonconfig')
REPO=Path(__file__).resolve().parents[2]/'NewServer/bin/commonconfig'
OUT=Path('D:/1.05/compat-audit-20261202/gm-testing-shop-npc-20261202')
SERVER=OUT/'server/runtime/bin/commonconfig'
CLIENT=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config')
class Tab:
    def __init__(self,text):
        self.newline='\r\n' if '\r\n' in text else '\n';self.final=text.endswith('\n')
        self.lines=text.splitlines();self.header=self.lines[0].split('\t')
    def rows(self):
        for i,line in enumerate(self.lines[1:],1):
            cols=line.split('\t');yield i,dict(zip(self.header,cols))
    def replace(self,i,row):self.lines[i]='\t'.join(row.get(k,'') for k in self.header)
    def append(self,row):self.lines.append('\t'.join(row.get(k,'') for k in self.header))
    def text(self):return self.newline.join(self.lines)+(self.newline if self.final else '')
def load(path):
    text,enc=crypto.decode_text(path.read_bytes());return Tab(text),enc
def write(path,data):path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
def paired_shop(tab):
    ids={'1','4','6','7','24','34'};added=0;result=[tab.lines[0]]
    for shopid in ids:
        group=[r for _,r in tab.rows() if r.get('ShopID')==shopid]
        if any(r.get('CostItemID1')=='MONEYTYPE_02' for r in group):raise ValueError('Mixed existing gold rows need explicit merge: '+shopid)
    indices={k:0 for k in ids}
    for _,row in tab.rows():
        sid=row.get('ShopID');cols=row.copy()
        if sid not in ids or not row.get('Index','').isdigit():result.append('\t'.join(row.get(k,'') for k in tab.header));continue
        indices[sid]+=1;cols['Index']=str(indices[sid]);result.append('\t'.join(cols.get(k,'') for k in tab.header))
        if row.get('CostItemID1')=='MONEYTYPE_01' and row.get('ItemID') not in {'1901','6910'}:
            twin=cols.copy();indices[sid]+=1;twin['Index']=str(indices[sid]);twin['CostItemID1']='MONEYTYPE_02';result.append('\t'.join(twin.get(k,'') for k in tab.header));added+=1
    tab.lines=result;return added
def npc_fix(tab):
    matches=[(i,r) for i,r in tab.rows() if r.get('TemplateID')=='6476'];assert len(matches)==1
    i,row=matches[0];row.update(NameID='活动任务',DisplayName='活动任务',IdentityName='活动任务',AIData='6476',ClientTemplateID='6476');tab.replace(i,row)
def ai_fix(tab):
    assert not any(r.get('AIID')=='6476' for _,r in tab.rows()),'AI6476 already exists; review before overwrite'
    base=next(r for _,r in tab.rows() if r.get('AIID')=='6155').copy()
    base.update(AIID='6476',ScriptName='default',WalkSpeed='0',RunSpeed='0',CanRun='0',WanderRange='0',WanderInterval='0',AlwaysRun='0')
    tab.append(base)
def birth_fix(raw):
    text=raw.decode('utf-8-sig');assert 'ApplyNewRoleTestGift' not in text
    text='Include("script/create_role/test_mode.lua");\n'+text
    at=text.rfind('end');assert at>=0
    text=text[:at]+'    ApplyNewRoleTestGift(oRole);\n'+text[at:]
    return text.encode('utf-8')
def main():
    OUT.mkdir(parents=True,exist_ok=True);report={'server':[],'client':[]}
    for name,fix in [('shop.txt',paired_shop),('npc.txt',npc_fix),('new_ai.txt',ai_fix)]:
        tab,enc=load(BASE/'setting'/name);before=(BASE/'setting'/name).read_bytes();value=fix(tab);after=tab.text().encode(enc)
        write(SERVER/'setting'/name,after);report['server'].append({'file':name,'before':crypto.sha(before),'after':crypto.sha(after),'new_gold_rows':value if name=='shop.txt' else None})
    raw=(BASE/'script/create_role/main.lua').read_bytes();write(SERVER/'script/create_role/main.lua',birth_fix(raw))
    write(SERVER/'script/create_role/test_mode.lua',Path(__file__).with_name('test_mode.lua').read_bytes())
    # Authoritative client definitions: no decoder tables or credentials are copied to the patch.
    key=Path('D:/WSCY/CQYH_无双/login-dotnet8/Wushuang.Launcher.Core/Resources/Wushuang.Launcher.ClientProfile.decoder.bin').read_bytes()
    tables=[bytes(key[v*256+p] for v in range(256)) for p in range(256)]
    inverse=[]
    for table in tables:
        inv=bytearray(256)
        for encrypted,plain in enumerate(table):inv[plain]=encrypted
        inverse.append(bytes(inv))
    for name in ['npc.txt','npc_fast.txt','quest.txt']:
        raw=(CLIENT/name).read_bytes();text,enc,kind=crypto.source_text(raw,tables);tab=Tab(text)
        changed=0
        for i,row in list(tab.rows()):
            if name.startswith('npc') and row.get('TemplateID')=='6476':
                row.update(NameID='活动任务',DisplayName='活动任务',IdentityName='活动任务');tab.replace(i,row);changed+=1
            elif name=='quest.txt' and row.get('Index','').startswith('Qst_Circle.Qst_MirDg03_42'):
                if row.get('StartNPCNew')=='6798':row['StartNPCNew']='6476';row['FinishNpcNew']='6476';tab.replace(i,row);changed+=1
        assert changed==(5 if name=='quest.txt' else 1),(name,changed)
        plain=tab.text().encode(enc);data=crypto.decrypt(plain,inverse) if kind=='ws-positional' else plain
        decoded,_,_=crypto.source_text(data,tables);assert decoded==tab.text()
        write(OUT/'client/MMOGame/Config'/name,data);report['client'].append({'file':name,'changed_rows':changed,'before':crypto.sha(raw),'after':crypto.sha(data)})
    (OUT/'staging-report.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(report,ensure_ascii=True))
if __name__=='__main__':main()
