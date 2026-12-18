"""Classify empty root variants against variable rows and exact WS rows."""
from pathlib import Path
import json,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from catalog import rows
def main():
    d=json.loads((BASE/'audit/roots.json').read_text(encoding='utf-8'));p='SpellCommonAttribute.';vars=rows('spell_var.txt');records=[]
    for root in d['roots']:
        for n in root['native']:
            sid=n[p+'ID'];rune=n[p+'RuneSlotID']
            handlers={k:v for k,v in n.items() if k.startswith(p+'On') and v.isdigit() and int(v)>0}
            v=[r for r in vars if r.get('ID')==sid and r.get('RuneSlotID')==rune]
            if handlers:continue
            c=next((r for r in root['client_variants'] if r.get(p+'RuneSlotID')==rune),{})
            records.append({'id':int(sid),'rune':int(rune),'native_type':n[p+'CastType'],'ws_type':c.get(p+'CastType'),'variable_rows':len(v),'descriptions':[{k:r.get(k) for k in ['Level','DetailDescription','RuneDescription']} for r in v[:1]],'review_only':True})
    (BASE/'audit/empty_variants.json').write_text(json.dumps(records,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(records,ensure_ascii=True))
if __name__=='__main__':main()
