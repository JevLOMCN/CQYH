"""Stage the evidenced infusion lifecycle; never deploy or reuse editor node IDs.

The original modifier package is empty. This is a native reconstruction of
documented behavior, not a recovery of its missing arithmetic graph.
"""
from pathlib import Path
import argparse, json
from rebuild_chains import Nodes, read_table, write_table, PREFIX


def rebuild(current, output):
    current, output = Path(current).resolve(), Path(output).resolve()
    if current == output:
        raise ValueError('Output must be an independent candidate directory')
    output.mkdir(parents=True, exist_ok=True)
    nodes = Nodes((current/'modifier_tree.mdf').read_bytes())
    h, spells, encoding = read_table(current/'spell.txt')
    ah, auras, aenc = read_table(current/'aura.txt')
    vh, variables, venc = read_table(current/'spell_var.txt')
    aliases=[]
    for row in variables:
        if row.get('ID')!='3213' or row.get('RuneSlotID')!='3':continue
        fields={row.get(f'Variable{i}'):i for i in range(1,13) if row.get(f'Variable{i}')}
        # Idempotent input may already have this strictly private alias.
        if 'X5' not in fields:
            if row.get('Level') not in ('0','1','2','3') or 'X2' not in fields:
                raise ValueError('Missing authored3213/rune3 speed parameter')
            slot=fields['X2'];row[f'Variable{slot}']='X5'
        else:
            if 'X2' in fields:raise ValueError('3213/rune3 X2 is no longer free')
            slot=fields['X5']
        value=row[f'Value{slot}']
        if value!=dict(zip(('0','1','2','3'),('-810','-1110','-1310','-1610'))).get(row.get('Level')):
            raise ValueError('Unexpected authored3213/rune3 speed value')
        aliases.append({'level':row['Level'],'parameter':'X5','value':value,'native_speed_effect':'unresolved; not applied'})
    if len(aliases)!=4:raise ValueError('Expected four3213/rune3 level aliases')
    # Native aura EffectValue is the flat contribution. Original32130/32/34/35
    # explicitly select X3 as EffectValue and X4 as EffectPct. Do not reinterpret
    # X4 as physical accuracy just because native lacks magic accuracy.
    hp = nodes.add('Sorc3213_MaxHp', 4, ('catMaxHp', 0, 0))
    mp = nodes.add('Sorc3213_Rune1_MaxMp', 4, ('catMaxMp', 0, 0))
    for rune, visible, hidden in ((0,32130,32131),(1,32132,32133),
                                  (2,32134,None),(3,32135,32136)):
        tail = nodes.add(f'Sorc3213_r{rune}_RecoveryAura',69,(hidden,0,0)) if hidden else 0
        cast = nodes.add(f'Sorc3213_r{rune}_InfusionAura',69,(visible,0,0),next_node=tail)
        matches=[r for r in spells if r.get(PREFIX+'ID')=='3213'
                 and r.get(PREFIX+'RuneSlotID')==str(rune)]
        if len(matches)!=1: raise ValueError(f'Expected one3213/rune{rune}')
        matches[0].update({PREFIX+'CastType':'4', PREFIX+'OnCast':str(cast),
                           PREFIX+'OnLearn':'0'})
    ids=set(map(str,range(32130,32137)))
    auras=[r for r in auras if r.get('TemplateID') not in ids]
    for aid in range(32130,32137):
        hidden=aid in (32131,32133,32136)
        r={key:'0' for key in ah[0]}
        r.update(Index=f'CQ_Skill_Sorcerer.{aid}',PackageFolder='CQ_Buff',
            TemplateID=str(aid),BuffName='妖能恢复' if hidden else '妖力灌体',
            Category='1',Group='3213',Duration='9000',
            Delay='3000' if hidden else '9000',Interval='3000' if hidden else '9000',
            InitStackCount='1',MaxStackCount='1',StrengthLevel='1',
            RemoveWhenDead='1',SaveToDB='0' if hidden else '1',
            HiddenToClient='1' if hidden else '0',HiddenToSelf='1' if hidden else '0',
            TimeCover='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',
            StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
            StackSameGroupSameCaster='3',StackSameGroupDiffCaster='3')
        if not hidden:
            r.update(EffectValueX='3',EffectPctX='4',
                     OnAppendID=str(mp if aid==32132 else hp))
        auras.append(r)
    evade=nodes.add('Sorc3215_Rune1_MagicEvasion',4,('catMagDodge',0,0))
    agility=nodes.add('Sorc3215_Rune2_Agility',4,('catAgility',0,0))
    devour_ids=set(map(str,range(32150,32154)))
    auras=[r for r in auras if r.get('TemplateID') not in devour_ids]
    for rune in range(4):
        aid=32150+rune
        cast=nodes.add(f'Sorc3215_r{rune}_DevourAura',69,(aid,0,0))
        matches=[r for r in spells if r.get(PREFIX+'ID')=='3215'
                 and r.get(PREFIX+'RuneSlotID')==str(rune)]
        if len(matches)!=1: raise ValueError(f'Expected one3215/rune{rune}')
        matches[0].update({PREFIX+'CastType':'4',PREFIX+'OnCast':str(cast),
                           PREFIX+'OnLearn':'0'})
        r={key:'0' for key in ah[0]}
        r.update(Index=f'CQ_Skill_Sorcerer.{aid}',PackageFolder='CQ_Buff',
            TemplateID=str(aid),BuffName='妖能吞噬',Category='1',Group='3211',
            Duration='5000',Delay='1000',Interval='1000',InitStackCount='1',
            MaxStackCount='1',StrengthLevel='1',RemoveWhenDead='1',SaveToDB='1',
            TimeCover='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',
            StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
            StackSameGroupSameCaster='3',StackSameGroupDiffCaster='3')
        if rune==1:r.update(EffectValueX='4',OnAppendID=str(evade))
        elif rune==2:r.update(EffectValueX='4',OnAppendID=str(agility))
        elif rune==3:r.update(EffectPctX='4')
        auras.append(r)
    write_table(output/'spell.txt',h,spells,encoding)
    write_table(output/'aura.txt',ah,auras,aenc)
    write_table(output/'spell_var.txt',vh,variables,venc)
    (output/'modifier_tree.mdf').write_bytes(nodes.raw)
    report={'reconstructed':[3213,3215], 'node_count':nodes.count,
        'evidenced':'80/100/120/150MP from unchanged spell_var;9sec aura;3sec crystal interval; rune2 immediate3 crystals',
        'interpretation':'X3 applied as native flat EffectValue to maxHP/maxMP; missing original arithmetic graph prevents claiming original scale',
        'devour_formula_hypothesis':'Each1sec of5sec: pay maxMP*X1/10000+X2; only on success heal maxHP*X3/10000. Original arithmetic nodes absent; explicit current-engine reconstruction, not exact original recovery.',
        'magic_accuracy_reconstruction':'class6 only: active infusion or rune3 devour EffectPct subtracts target native magic evasion; no physical-accuracy substitution/attributeABI extension',
        'authored_speed_parameter_preserved':aliases,
        'speed_units':'native speeds are frames per step(walk1grid,run2grids). OriginalX5 arithmetic missing; direct milliseconds conversion produced invalidwalk-4/run0 and was withdrawn. No speed modifier is referenced.',
        'pending':['3213 rune3 authoredX5 movement formula unresolved; speed effect intentionally not applied',
                   'original arithmetic graph unavailable; live cost/heal/status tests still required'],
        'required_source':['aura_instance.cpp','spell_bullet.cpp','spell_handler.cpp','sorcerer_cond_switch_policy.h'],
        'no_deployment':True}
    (output/'manifest.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    return report


if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--current',required=True);p.add_argument('--output',required=True)
    a=p.parse_args();print(json.dumps(rebuild(a.current,a.output),ensure_ascii=False))
