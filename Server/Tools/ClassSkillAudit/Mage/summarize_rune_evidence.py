"""Consolidate three real probe reports; fail closed on missing behavioral evidence."""
from pathlib import Path
import argparse,hashlib,json


def verify(paths):
    reports={}
    for path in paths:
        r=json.loads(path.read_text(encoding='utf8'))
        assert r['success'] and r['ws_verified'],(str(path),r.get('error'))
        assert r['owned_roles_only'] and 192 not in (r['caster'],r['victim'])
        assert not r['direct_hp_modification'] and not r['gm_triggered_effect']
        assert r['effect_state']['caster']==r['caster']
        assert all(c['hits'] and not c['errors'] for c in r['casts'])
        assert any(h['delta']<0 for c in r['casts'] for h in c['hits'])
        if r['rune'] in (1,3):assert any(h['delta']<0 for h in r['casts'][-1]['hits'])
        assert r['rune'] not in reports
        reports[r['rune']]=r
    assert set(reports)=={1,2,3}
    assert len({r['gs_sha256'] for r in reports.values()})==1,'Different deployment baselines'
    fire=reports[1];assert fire['effect_state']['aura']==25521
    assert len([t for t in fire['burn_ticks'] if t['delta']<0])>=3
    for rune,ids,field,basefield in ((2,(9,),'caster_attribute_changes','before_caster_attributes'),
                                     (3,(18,19),'target_attribute_changes','before_target_attributes')):
        r=reports[rune]
        assert r['effect_state']['aura']=={2:25525,3:25533}[rune]
        assert r['effect_state']['duration']=={2:10000,3:1500}[rune]
        for attr in ids:
            baseline=r[basefield][str(attr)]
            values=[d['value'] for d in r[field] if d['attr']==attr]
            assert values and max(values)>baseline and values[-1]==baseline
            if rune==2:assert max(values)==baseline+10
    return dict(success=True,ws_verified=True,gui_verified=False,
                gs_sha256=fire['gs_sha256'],
                evidence=[dict(path=str(p.resolve()),sha256=hashlib.sha256(p.read_bytes()).hexdigest()) for p in paths],
                burn_deltas=[t['delta'] for t in fire['burn_ticks']],
                lightning_attribute_changes=reports[2]['caster_attribute_changes'],
                ice_attribute_changes=reports[3]['target_attribute_changes'],
                scope='Three real normal-cast rune effects, natural expiry/removal and rollback asserted by successful probes',
                reconstructed_boundary='Ice slow magnitude188ms, native rank coefficient and WS first2s burn retained; no official numeric equivalence or GUI claim')


def main():
    parser=argparse.ArgumentParser();parser.add_argument('reports',type=Path,nargs=3)
    parser.add_argument('--output',type=Path,required=True);a=parser.parse_args()
    report=verify(a.reports);a.output.write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf8')
    print(json.dumps(dict(success=True,ws_verified=True,burn_deltas=report['burn_deltas'])))


if __name__=='__main__':main()
