"""Read-only schedule gaps: a populated OnEx node with time0 never executes."""
from pathlib import Path
import json,sys
from catalog import rows
def main():
    findings=[]
    for row in rows('spell.txt'):
        cls=row.get('SpellCommonAttribute.Class')
        if cls not in ('1','2','16'):continue
        for phase in range(1,6):
            node=int(row.get('SpellCommonAttribute.OnExCast'+str(phase)) or 0)
            when=int(row.get('SpellCommonAttribute.ExCastTime'+str(phase)) or 0)
            if node and when<=0:
                findings.append({'class_mask':int(cls),'id':int(row['SpellCommonAttribute.ID']),'rune':int(row['SpellCommonAttribute.RuneSlotID']),'phase':phase,'node':node,'time':when,'name':row.get('ClientCommonAttribute.AbilityName'),'review_only':True})
    Path(sys.argv[1]).write_text(json.dumps(findings,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps({'findings':len(findings),'by_class':{c:sum(f['class_mask']==c for f in findings) for c in (1,16,2)}},ensure_ascii=True))
if __name__=='__main__':main()
