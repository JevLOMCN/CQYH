"""Inventory the six professions and preserve decoded native/client roots."""
from pathlib import Path
import csv,io,json,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import ws_settings_sync as crypto
ROOT=Path(r'D:\1.05\server-runtime-ws\bin\commonconfig')
ORDER=[(3,'archer',8),(2,'rogue',4),(5,'spear',64),(0,'warrior',1),(4,'taoist',16),(1,'mage',2)]
def rows(name):
    text,_=crypto.decode_text((ROOT/'setting'/name).read_bytes())
    return list(csv.DictReader(io.StringIO(text),delimiter='\t'))
def main():
    out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
    spells=rows('spell.txt');summaries=[]
    for cls,name,mask in ORDER:
        roots=[r for r in spells if r.get('SpellCommonAttribute.ID','').isdigit()
            and r.get('SpellCommonAttribute.RuneSlotID')=='0' and r.get('SpellCommonAttribute.CanEquip')=='1'
            and (int(r.get('SpellCommonAttribute.Class') or 0)&mask) and not(int(r.get('SpellCommonAttribute.Class') or 0)&128)]
        ids={r['SpellCommonAttribute.ID'] for r in roots}
        record={'class':cls,'name':name,'roots':roots,'variants':[r for r in rows('spell_var.txt') if r.get('ID') in ids]}
        (out/(name+'.json')).write_text(json.dumps(record,ensure_ascii=False,indent=2),encoding='utf-8')
        brief=[{'id':r['SpellCommonAttribute.ID'],'name':r.get('ClientCommonAttribute.AbilityName'),'description':r.get('SpellCommonAttribute.Description'),'target':r.get('SpellCommonAttribute.TargetObjectType')} for r in roots]
        summaries.append({'class':cls,'name':name,'skills':brief})
    (out/'summary.json').write_text(json.dumps(summaries,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(summaries[0],ensure_ascii=True))
if __name__=='__main__':main()
