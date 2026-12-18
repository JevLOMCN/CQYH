from pathlib import Path
import csv,re,json,hashlib
root=Path(r'D:\1.05\compat-audit-20261211\swven-settings-full\client-export\config');out=Path(r'D:\1.05\1.05CQYH\CQYH\Server\NewServer\inc\gameworld');audit=Path(__file__).parent
load=lambda n:list(csv.DictReader((root/n).open(encoding='utf16',newline=''),delimiter='\t'))
cout=[r for r in load('Couture.txt')if r['ID'].isdigit() and int(r['ID'])>0];sets=[r for r in load('CoutureSet.txt')if r['SetID'].isdigit()and int(r['SetID'])>0];items=load('item.txt');parts={'ecpHead':0,'ecpChest':1,'ecpFeet':2};byname={r['Name']:r for r in cout};activation=[]
for r in items:
 if not r['ID'].isdigit() or not('Couture'in r['Script']):continue
 base=re.split(r'\(',r['Name'])[0];c=byname.get(base)
 if not c:continue
 duration=int(r['LimitTime'] or 0)
 if not duration:
  m=re.search(r'\((\d+)\u5929\)',r['Name']);duration=int(m[1])*86400 if m else 0
 activation.append((int(r['ID']),int(c['ID']),duration))
assert len(cout)==15 and len({int(c['ID'])for c in cout})==15
lines=['#pragma once','#include "attribute_def.h"','// Generated from current swven Couture/CoutureSet/item. Do not hand edit.','namespace cqyh::appearance::data {','struct Couture { int id,slot,set; };','inline constexpr Couture Coutures[]={']
lines += [f' {{{r["ID"]},{parts[r["Type"]]},{r["SetSerial"]}}},'for r in cout];lines += ['};','struct Activation { int item,couture,seconds; };','inline constexpr Activation Activations[]={']+[f' {{{i},{c},{d}}},'for i,c,d in activation]+['};','struct Set { int id,cls,count,attrs[3],aura,tempAura,power; };','inline constexpr Set Sets[]={']
for r in sets:
 ints=lambda x:int(r.get(x)or 0)
 lines.append(' {%d,%d,%d,{%d,%d,%d},%d,%d,%d},'%(ints('SetID'),ints('Class'),ints('Count'),ints('Attribute1'),ints('Attribute2'),ints('Attribute3'),ints('SetAura'),ints('TempAura'),ints('Power')))
lines+=['};'];attr_ids={int(r[k])for r in sets for k in ['Attribute1','Attribute2','Attribute3']if r.get(k)and int(r[k])>0};effects=[r for r in load('attribute.txt')if r['AttributeID'].isdigit()and int(r['AttributeID'])in attr_ids];assert len(effects)==len(attr_ids)and all(r['Key']=='cmi_A'for r in effects);lines+=['struct Effect { int id,attribute,value,holyMax; };','inline constexpr Effect Effects[]={']
for r in effects:
 holy=r['Param1']=='catMaxIgnoreDefDmg';lines.append(' {%s,%s,%s,%s},'%(r['AttributeID'],'0'if holy else r['Param1'],'0'if holy else r['Param2'],r['Param2']if holy else '0'))
lines+=['};','}'];(out/'ws_appearance_data.generated.h').write_text('\n'.join(lines)+'\n',encoding='utf8')
report={'source':'current swven exported config','coutures':len(cout),'sets':len(sets),'activation_items':len(activation),'items':activation,'sources':{n:hashlib.sha256((root/n).read_bytes()).hexdigest()for n in ['Couture.txt','CoutureSet.txt','item.txt','attribute.txt']},'gui_verified':False}
(audit/'catalog-audit.json').write_text(json.dumps(report,indent=2),encoding='utf8');print('coutures',len(cout),'sets',len(sets),'activation_items',len(activation))
