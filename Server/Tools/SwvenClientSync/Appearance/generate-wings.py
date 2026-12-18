from pathlib import Path
import csv,json,hashlib
p=Path(r'D:\1.05\compat-audit-20261211\swven-settings-full\client-export\config')
load=lambda n:list(csv.DictReader((p/n).open(encoding='utf16',newline=''),delimiter='\t'))
wing=[r for r in load('wings.txt')if r['ID'].isdigit()and int(r['ID'])>0]
level=[r for r in load('wings_level.txt')if r['Level'].isdigit()and int(r['Level'])>0]
special={'catMinIgnoreDefDmg':0,'catMaxIgnoreDefDmg':1,'catMinIgnoreDefResist':2,'catMaxIgnoreDefResist':3,'catBurningResist':4,'catBleedingResist':5}
lines=['#pragma once','#include "attribute_def.h"','// Current swven wings data; values are never derived from old third-party packets.','namespace cqyh::appearance::data {','struct Wing {int id,hpRate,power,exp,aura;};','inline constexpr Wing Wings[]={']
lines += [' {%s,%s,%s,%s,%s},'%(r['ID'],r['AttributeValue'],r['Power'],r['Exp'],r['AuraID']or'0')for r in wing]
lines += ['};','struct WingLevel {int level,power,minMain,maxMain,heal,burn,accurate,magHit,extra[6];};','inline constexpr WingLevel WingLevels[]={']
for r in level:
 extra=[0]*6
 for n in [1,2]:
  key=r['AttributeID'+str(n)]
  if key in special:extra[special[key]]+=int(r['AttributeValue'+str(n)]or 0)
 fields=['Level','Power','MainAttrValueMin','MainAttrValueMax','HealAttrValue','BleedingOrBurningAttrValue','AccurateAttrValue','MagAccurateAttrValue']
 lines.append(' {'+','.join(r[k]or'0'for k in fields)+',{'+','.join(map(str,extra))+'}},')
lines += ['};','}']
out=Path(r'D:\1.05\1.05CQYH\CQYH\Server\NewServer\inc\gameworld\ws_wing_data.generated.h');out.write_text('\n'.join(lines)+'\n',encoding='utf8')
Path(__file__).with_name('wing-catalog-audit.json').write_text(json.dumps({'wings':len(wing),'levels':len(level),'reserved_vars':{'1957':'skill slot 0','1958':'skill slot 1','1959':'skill slot 2'},'sources':{n:hashlib.sha256((p/n).read_bytes()).hexdigest()for n in ['wings.txt','wings_level.txt']},'gui_verified':False},indent=2),encoding='utf8')
print(len(wing),len(level))
