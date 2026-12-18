"""Stage explicit, evidence-backed 1.05 Sorcerer event-chain repairs.

Never treat unresolved original node IDs as indices into another generation's
modifier tree. Unimplemented state/pet/rune semantics remain listed in manifest.
Input is a working settings snapshot; output must be a separate directory.
"""
from pathlib import Path
import argparse, csv, io, json, struct

PREFIX = 'SpellCommonAttribute.'
STRIDE = 3236

def read_table(path):
    raw = path.read_bytes()
    encoding = 'utf-16' if raw[:2] in (b'\xff\xfe', b'\xfe\xff') else 'utf-8-sig'
    rows = list(csv.reader(io.StringIO(raw.decode(encoding)), delimiter='\t'))
    return rows[:2], [dict(zip(rows[0], row)) for row in rows[2:] if row], encoding

def write_table(path, headers, rows, encoding):
    # Native CTabFile consumes physical TSV lines, not CSV quoted multiline
    # cells. Original editor descriptions contain real line breaks; retaining
    # them creates bogus rows with ID -1 at runtime.
    def cell(value):
        return str(value).replace('\r\n','<Br>').replace('\r','<Br>').replace('\n','<Br>').replace('\t',' ')
    lines = ['\t'.join(map(cell, row)) for row in headers]
    lines += ['\t'.join(cell(row.get(key,'')) for key in headers[0]) for row in rows]
    path.write_text('\r\n'.join(lines)+'\r\n', encoding=encoding, newline='')

class Nodes:
    def __init__(self, raw):
        self.raw = bytearray(raw)
        tag, version, self.count = struct.unpack_from('<IIi', raw)
        assert (tag, version) == (0x46434b4d, 4)
        assert len(raw) == 12 + self.count * STRIDE
        self.names = {}
        for index in range(self.count):
            name = raw[12+index*STRIDE+24:12+index*STRIDE+152].split(b'\0')[0]
            self.names[name.decode(errors='replace')] = index

    def add(self, name, key, params=(0, 0, 0), *, kind=0, next_node=0, false_node=0, x_types=(0, 0, 0)):
        name = 'WS105_' + name
        index = self.names.get(name, self.count)
        block = bytearray(STRIDE)
        struct.pack_into('<6i', block, 0, kind, 0, 0, false_node, next_node, key)
        encoded = name.encode()
        assert len(encoded) < 128
        block[24:24+len(encoded)] = encoded
        for j, value in enumerate(params):
            offset = 152+j*1028
            struct.pack_into('<i', block, offset, x_types[j])
            value = str(value).encode()
            assert len(value) < 1024
            block[offset+4:offset+4+len(value)] = value
        if index == self.count:
            self.raw.extend(block)
            self.names[name] = index
            self.count += 1
        else:
            self.raw[12+index*STRIDE:12+(index+1)*STRIDE] = block
        struct.pack_into('<i', self.raw, 8, self.count)
        return index

def rebuild(current, original, output):
    current, original, output = map(lambda p: Path(p).resolve(), (current, original, output))
    assert output != current and output != original
    output.mkdir(parents=True, exist_ok=True)
    h, rows, encoding = read_table(current/'spell.txt')
    _, originals, _ = read_table(original/'spell.txt.1.05new')
    original_by_name = {r['Index']: r for r in originals}
    event_names = {(r['id'],r['rune']):r['events'] for r in json.loads(
        Path(__file__).with_name('original_event_names.json').read_text(encoding='utf-8'))}
    nodes = Nodes((current/'modifier_tree.mdf').read_bytes())
    # Native bullet modifier 1 is flat + attack * percent / 10000. Both
    # operands are per-level/per-rune X variables, not guessed constants.
    formula = nodes.add('Sorc_X1_plus_X2', 1, kind=1, x_types=(1, 2, 0))
    multi_hit = nodes.add('Sorc_AreaDamage', 6)
    area = nodes.add('Sorc_ScanArea', 70, next_node=multi_hit)
    single = nodes.add('Sorc_SingleDamage', 5)
    resentment = nodes.add('Sorc3208_TargetOrGround',5,false_node=area)
    soul_tick = nodes.add('Sorc3210_DotTick',63)
    soul_run = nodes.add('Sorc3210_RunPenalty',4,('catRunSpeed',0,0),x_types=(0,4,0))
    soul_walk = nodes.add('Sorc3210_WalkPenalty',4,('catWalkSpeed',0,0),
                          x_types=(0,3,0),next_node=soul_run)
    soul_snapshot = nodes.add('Sorc3210_DamageSnapshot',239,(10000,0,0),
                              x_types=(0,2,0),next_node=soul_walk)
    soul_apply = {r:nodes.add(f'Sorc3210_r{r}_Dot',4,(32100+r,0,0),kind=1)
                  for r in range(4)}
    crystal_heal=nodes.add('Sorc3204_CrystalHeal',63)
    crystal_auto=nodes.add('Sorc3204_AutoPassive',192,(2,0,0))
    crystal_remove_alt=nodes.add('Sorc3204_RemoveFiveCrystals',60,(32042,0,0))
    crystal_remove=nodes.add('Sorc3204_RemoveCrystals',60,(32041,0,0),next_node=crystal_remove_alt)
    crystal_equip={}
    for rune in range(4):
        add=nodes.add(f'Sorc3204_r{rune}_AddCrystal',69,(32042 if rune==1 else 32041,0,0))
        crystal_equip[rune]=nodes.add(f'Sorc3204_r{rune}_Regeneration',26,(0,add,0),x_types=(1,0,0))
    # OriginalCQ_SorcererMissile.32110/12/13: a placed six-second
    # missile with an initial hit and repeated GenerateBulletToEachTarget.
    # Keep the summon-only rune32111 outside this damage recipe.
    swamp_tick = nodes.add('Sorc3211_MissileEachTarget', 2, kind=2)
    swamp_initial = {r:nodes.add(f'Sorc3211_r{r}_InitialChild',1,(32110+r,0,0),kind=2)
                     for r in (0,2,3)}
    swamp_cast = {r: nodes.add(f'Sorc3211_r{r}_PlaceMissile',7,(32110+r,0,0))
                  for r in (0,2,3)}
    # Reconstructed from original32050/32051 Buff properties and3205 X1.
    # Modifier4 is reversible: removal/expiration rolls the same attribute
    # contribution back, instead of repeatedly subtracting from base stats.
    curse_mag = nodes.add('Sorc_Curse_MaxMagDef', 4, ('catMaxMagDef', 0, 0))
    curse_phy = nodes.add('Sorc_Curse_MaxPhyDef', 4, ('catMaxPhyDef', 0, 0))
    curse_both = nodes.add('Sorc_Curse_BothDef', 4, ('catMaxMagDef', 0, 0), next_node=curse_phy)
    curse_cast = {
        0: nodes.add('Sorc3205_BaseAura', 9, (32050, 0, 0)),
        1: nodes.add('Sorc3205_Rune1Aura', 9, (32051, 0, 0)),
    }
    parents = {}
    for rune in range(4):
        obj, ground = 32010+2*rune, 32011+2*rune
        fallback = nodes.add(f'Sorc3201_r{rune}_Ground', 206, (ground, 0, 0))
        parents[(3201, rune)] = nodes.add(f'Sorc3201_r{rune}_Target', 205, (obj, 0, 0), false_node=fallback)
    leech_area = nodes.add('Sorc3209_SecondaryScan', 99, next_node=multi_hit)
    leech_cast = {}
    for rune in range(4):
        secondary=nodes.add(f'Sorc3209_r{rune}_Secondary',205,(32090+rune,0,0))
        leech_cast[rune]=nodes.add(f'Sorc3209_r{rune}_Main',5,next_node=secondary)
    changes = []
    for row in rows:
        original_row = original_by_name.get(row.get('Index'))
        if not original_row or not row.get('PackageFolder','').startswith('07_Sorcerer'):
            continue
        sid, rune = int(row[PREFIX+'ID']), int(row[PREFIX+'RuneSlotID'])
        updates = {}
        if sid == 3201:
            updates = {'OnCast': 0, 'OnExCast1': parents[(sid, rune)], 'BeforeEffect': 0}
            updates['ExCastTime1'] = original_row[PREFIX+'ExCastTime1']
        elif 32010 <= sid <= 32017 or sid in (32170,32171):
            # Rune 1 explicitly has an area shape/target count in original1.05.
            updates = {'OnCast': area if sid in (32012, 32013) or sid % 2 else single,
                       'OnExCast1': 0, 'BeforeEffect': formula}
        elif sid in (3202, 3209):
            # Every channel tick enters OnCast. ExCast is a preparation event,
            # not a substitute for the repeating cast callback.
            updates = {'OnCast': leech_cast[rune] if sid==3209 else single, 'OnExCast1': 0, 'BeforeEffect': formula}
            for key in ('PrepareType', 'PrepareTimeMin', 'PrepareTimeMax', 'Interval', 'AccumulateTimeMax'):
                if PREFIX+key in original_row:
                    updates[key] = original_row[PREFIX+key]
        elif 32090 <= sid <= 32093:
            # Original child shape is a5-grid rectangle, max2 secondary
            # targets. Key99 explicitly removes the locked main target so its
            # stronger parent hit is not applied a second time each tick.
            updates = {'OnCast':leech_area,'OnExCast1':0,'BeforeEffect':formula}
        elif sid == 3205 and rune in curse_cast:
            updates = {'OnCast': curse_cast[rune], 'OnExCast1': 0, 'BeforeEffect': 0, 'AfterEffect': 0}
        elif sid == 3204:
            # Reconstruct the passive lifecycle with native timer registration.
            # X1 controls regeneration, X2 the per-crystal heal. Native aura
            # stacking multiplies that heal; rune1 has the authored five cap.
            updates={'OnEquip':crystal_equip[rune],'OnUnEquip':crystal_remove}
            if rune==0:updates['OnLearn']=crystal_auto
        elif sid == 3211 and rune in swamp_cast:
            updates = {'OnCast':0, 'OnExCast1':swamp_cast[rune],
                       'ExCastTime1':original_row[PREFIX+'ExCastTime1'],
                       'BeforeEffect':formula, 'AfterEffect':0}
        elif sid in (32110,32112,32113):
            updates = {'OnCast':area,'OnExCast1':0,'BeforeEffect':formula,'AfterEffect':0}
        elif sid in (3207,3218,3214):
            # These already have valid native single/multi target callbacks,
            # but the generic backport discarded their original X1 flat term.
            updates = {'BeforeEffect':formula}
        elif sid in (3208,3210):
            # Their original damage event is OnCast; ExCast1 is a shooting
            # presentation event. A single locked-target bullet at ExCast
            # cannot hit a SmartPos cast without an object target.
            updates = {'OnCast':single if sid==3210 else resentment,'OnExCast1':0,'BeforeEffect':formula,
                       'ExCastTime1':original_row[PREFIX+'ExCastTime1']}
            if sid==3210: updates['AfterEffect']=soul_apply[rune]
        elif sid != 3200 and event_names.get((sid,rune),{}).get('OnCast') == 'SingleBulletEffect':
            # The original asset identifies a direct damage callback. Legacy
            # backport put it in ExCast even for templates with no ExCast point.
            # Smart-position/direction spells require a scan at their real
            # submitted target location; only object-locked casts use key5.
            updates = {'OnCast': single if original_row[PREFIX+'LockType']=='1' else area,
                       'OnExCast1': 0, 'BeforeEffect': formula}
        # Original1.05 data uses the eighth class bit; this seven-class server
        # exposes Sorcerer as class6. Keep the original bit and add its native
        # alias. Pet-only class masks (for example32) must remain untouched.
        class_mask=int(row[PREFIX+'Class'])
        if class_mask&128 and not class_mask&64:
            updates['Class']=class_mask|64
        if not updates:
            continue
        for key, value in updates.items():
            row[PREFIX+key] = str(value)
        changes.append({'id': sid, 'rune': rune, 'events': updates})
    # Child spell progression is essential: template existence without level
    # entries causes native FindSpellTemplate to reject the sub-spell.
    ph, progress, penc = read_table(current/'spell_progress.txt')
    keys = {(r['SpellID'], r['RuneSlot'], r['Level']) for r in progress}
    for parent in list(progress):
        if parent['SpellID'] not in ('3201','3209','3211'):
            continue
        rune = int(parent['RuneSlot'])
        # The progress table normally stores only RuneSlot0. A rune reuses
        # that parent level but casts a distinct child with RuneSlot0, so all
        # of its children need independent level rows.
        if parent['SpellID']=='3201':children=range(32010,32018) if rune==0 else (32010+2*rune,32011+2*rune)
        elif parent['SpellID']=='3209':children=range(32090,32094) if rune==0 else (32090+rune,)
        elif rune==0:children=(32110,32112,32113)
        elif rune in (2,3):children=(32110+rune,)
        else:continue
        for child in children:
            clone = dict(parent, SpellID=str(child), RuneSlot='0', ConsumePts='0', RequireLevel='0', RequireItem='0', RequireItemCount='0')
            key = (clone['SpellID'], clone['RuneSlot'], clone['Level'])
            if key not in keys:
                progress.append(clone)
                keys.add(key)
    # Restore Chinese descriptions and original X variables only for Sorcerer.
    vh, variables, venc = read_table(current/'spell_var.txt')
    _, original_vars, _ = read_table(original/'spell_var.txt.1.05new')
    sorcerer_ids = {r[PREFIX+'ID'] for r in originals if r.get('PackageFolder','').startswith('07_Sorcerer')}
    variables = [r for r in variables if r.get('ID') not in sorcerer_ids]
    variables += [r for r in original_vars if r.get('ID') in sorcerer_ids]
    write_table(output/'spell.txt', h, rows, encoding)
    write_table(output/'spell_progress.txt', ph, progress, penc)
    write_table(output/'spell_var.txt', vh, variables, venc)
    (output/'modifier_tree.mdf').write_bytes(nodes.raw)
    ah, auras, aenc = read_table(current/'aura.txt')
    # Do not copy editor OnAppendID13749: it belongs to another modifier-tree
    # generation and points at an unrelated node in this server.
    auras = [r for r in auras if r.get('TemplateID') not in
             ('32050','32051','32041','32042','32100','32101','32102','32103')]
    for rune in range(4):
        aura={key:'0' for key in ah[0]}
        aura.update(Index='CQ_Skill_Sorcerer.'+str(32100+rune),PackageFolder='CQ_Buff',
                    TemplateID=str(32100+rune),BuffName='锁灵咒',Group='3210',
                    Category='2',Type='50',Duration='5000',Interval='1000',
                    InitStackCount='1',MaxStackCount='1',StrengthLevel='1',
                    RemoveWhenDead='1',EffectDecay='1',EffectValueX='1',AttackType='2',
                    StackSameIdSameCaster='1',StackSameTypeSameCaster='1',StackSameGroupSameCaster='3',
                    StackSameIdDiffCaster='3',StackSameTypeDiffCaster='3',StackSameGroupDiffCaster='3',
                    OnAppendID=str(soul_snapshot),OnTimeupID=str(soul_tick))
        auras.append(aura)
    for aid, append, interval, name in ((32050,curse_mag,2000,'扰心咒'),(32051,curse_both,10000,'蚀骨印')):
        aura = {key:'0' for key in ah[0]}
        aura.update(Index='CQ_Skill_Sorcerer.'+str(aid), PackageFolder='CQ_Buff',
                    TemplateID=str(aid), BuffName=name, Category='2', Type='53', Group='3205',
                    Duration='10000', Delay='1000', Interval=str(interval),
                    InitStackCount='1', MaxStackCount='1', StrengthLevel='1',
                    RemoveWhenDead='1', SaveToDB='1', EffectDecay='1', EffectValueX='1',
                    OnAppendID=str(append), StackSameIdSameCaster='1', StackSameTypeSameCaster='1',
                    StackSameGroupSameCaster='3', StackSameIdDiffCaster='1',
                    StackSameTypeDiffCaster='1', StackSameGroupDiffCaster='3')
        auras.append(aura)
    for aid,cap in ((32041,3),(32042,5)):
        aura={key:'0' for key in ah[0]}
        aura.update(Index='CQ_Skill_Sorcerer.'+str(aid),PackageFolder='CQ_Buff',
                    TemplateID=str(aid),BuffName='妖能结晶',Group='3204',
                    TimeCover='1',Eternal='1',RemoveWhenDead='1',SaveToDB='1',
                    TrigOnRemoveWhenDispel='1',TrigOnRemoveWhenTimeup='1',
                    Category='1',Type='51',DisplayGroup='2',Duration='10000',
                    Delay='1000',Interval='3000',InitStackCount='1',MaxStackCount=str(cap),
                    StrengthLevel='1',DisplayValue='30',EffectValueX='2',
                    StackSameIdSameCaster='2',StackSameTypeSameCaster='3',StackSameGroupSameCaster='3',
                    StackSameIdDiffCaster='2',StackSameTypeDiffCaster='3',StackSameGroupDiffCaster='3',
                    OnTimeupID=str(crystal_heal))
        auras.append(aura)
    write_table(output/'aura.txt', ah, auras, aenc)
    mh, missiles, menc = read_table(current/'missile.txt')
    _, original_missiles, _ = read_table(original/'missile.txt.1.05new')
    restored_missiles={r['ID']:dict(r) for r in original_missiles
                       if r['ID'] in ('32110','32112','32113')}
    for row in restored_missiles.values():
        # Cached editor node IDs belong to a different modifier generation.
        for key in row:
            if key.startswith('On') and key.endswith('ID'):row[key]='0'
        row['OnCreateID']=str(swamp_initial[int(row['ID'])-32110])
        row['OnTimeupID']=str(swamp_tick)
    missiles=[restored_missiles.pop(row['ID'],row) for row in missiles]
    missiles.extend(restored_missiles.values())
    write_table(output/'missile.txt',mh,missiles,menc)
    manifest = {'changes': changes, 'node_count': nodes.count,
                'all_skills_complete':False,
                'reconstruction_notes':{
                    '3204':'Native periodic reconstruction: X1 is used as regeneration milliseconds; original node parameters are unavailable. Kill proc and client stack FX remain unverified.',
                    '3207_3208_3210_3214':'Direct damage repaired; secondary healing, DOT, shields and rune triggers are not implied by a successful damage test.',
                    '3211':'Initial child damage and placed missile periodic damage are separate; summon-only rune32111 remains pending.'},
                'pending': ['rune-specific stack triggers and aura dependencies',
                            'WarSoul NPC, AI, pattern and pet lifecycle',
                            'remaining Sorcerer state, healing and missile chains',
                            'actual client visual and multi-tick verification']}
    (output/'manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf-8')
    return manifest

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    for arg in ('current', 'original', 'output'):
        parser.add_argument('--'+arg, required=True)
    args = parser.parse_args()
    report = rebuild(args.current, args.original, args.output)
    print(json.dumps({'changed_objects': len(report['changes']), 'node_count': report['node_count'], 'pending': report['pending']}))
