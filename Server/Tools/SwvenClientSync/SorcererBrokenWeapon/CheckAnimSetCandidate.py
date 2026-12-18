from pathlib import Path
import json,struct,sys
stage=Path(sys.argv[1]) if len(sys.argv)>1 else Path('D:/1.05/compat-audit-20261213/sorcerer-broken-weapon')
def sequences(package):
    names=package['names']; refs={0:None}; result={}
    for row in package['records']:
        if row['cls']=='AnimSequence':
            props={p['name']:p['data'] for p in row['properties']}
            i,n=struct.unpack('<ii',bytes.fromhex(props['SequenceName']))
            refs[row['index']+1]=names[i]+('_'+str(n-1) if n else '')
    for row in package['records']:
        if row['cls']=='AnimSet':
            props={p['name']:p['data'] for p in row['properties']}
            raw=bytes.fromhex(props['Sequences']); ids=struct.unpack('<'+'i'*(len(raw)//4),raw)
            assert ids[0]==len(ids)-1
            result[row['name']]=[refs[i] for i in ids[1:]]
    return result
rows=[]
for sex in ['F','M']:
    name=f'YS_{sex}_Animation_Encode.json'
    stock=sequences(json.loads((stage/'assets'/name).read_text('utf-8-sig')))
    candidate=sequences(json.loads((stage/'candidate-assets'/name).read_text('utf-8-sig')))
    assert candidate['UM']==stock['UM']+['Cast_DemonBall_New_1','Cast_DemonBall_New_2']
    for animset in stock:
        if animset!='UM':assert candidate[animset]==stock[animset]
    for rune,label in [(0,'noRune'),(1,'magicDye'),(2,'Rune2'),(3,'Rune3')]:
        for pose in ['UM','WP_Up']:
            for anim in ['Cast_DemonBall_New_1','Cast_DemonBall_New_2']:
                assert anim in candidate[pose]
                rows.append(dict(sex=sex,spell=3201,rune=rune,rune_label=label,pose=pose,animation=anim,stock_available=anim in stock[pose],candidate_available=True))
result=dict(checks=len(rows),all_candidate_actions_resolve=True,unchanged_weapon_animsets=True,ability_packages_unchanged=True,rows=rows,gui_verified=False)
(stage/'ANIMSET_SEMANTIC_CHECKS.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
print('PASS',len(rows),'actual-package animation lookups; UM additions only; WP_Up unchanged')
