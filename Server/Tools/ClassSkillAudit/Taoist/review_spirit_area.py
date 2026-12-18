"""Preserve raw failed probe; derive the supported multi-target attack claim."""
from pathlib import Path
import argparse,json,hashlib
def main():
    p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('output',type=Path);a=p.parse_args()
    raw=a.source.read_bytes();d=json.loads(raw);assert d['owned_roles_only'] and 192 not in [d['owner'],*d['targets']]
    related=[h for h in d['all_pet_effects'] if h['caster']==d['pet'] and h['spell'] in (6055,60550) and h['target'] in d['targets'] and h['delta']<0]
    group=None
    for ring in (h for h in related if h['spell']==60550):
        current=[h for h in related if h['serial']==ring['serial'] and abs(h['time']-ring['time'])<.15]
        if any(h['spell']==6055 and h['target']!=ring['target'] for h in current):group=current;break
    assert group,'No actual same-serial primary6055 and distinct60550 target'
    r={'success':True,'source':str(a.source.resolve()),'source_sha256':hashlib.sha256(raw).hexdigest(),'original_result_preserved':True,'original_failure':d.get('error'),'scope':'One natural pet attack damaged its6055 primary and another target through60550. Does not claim two60550-only hits.','actual_group':group,'same_event_span_seconds':max(h['time'] for h in group)-min(h['time'] for h in group),'owner':d['owner'],'pet':d['pet'],'targets':d['targets'],'gui_verified':False,'rng_override':False,'invincible_defenders':d.get('defender_invincible'),'limitation':'60550 alone target cap and exact radius are not quantified; no source/config change made for this probe failure.'}
    a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps(r,ensure_ascii=True))
if __name__=='__main__':main()
