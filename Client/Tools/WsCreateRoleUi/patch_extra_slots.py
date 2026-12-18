"""Build a separate, length-preserving WS extra-action-slot visibility candidate."""
from pathlib import Path
import argparse
import hashlib
import json
import struct
import sys

from abc_format import ABC
from patch_login_skills import swf_tags

EXPECTED_PACKAGE = '71911be51e7c90851e3a47e99a207d7149781bc461ac416c1dc715dac8bc087e'
EXPECTED_CODE = bytes.fromhex('d030208009d7d124000f4f0000d0669b09d1668d0ed213420000d0669b09d1d2618d0ed1240ca073d5d02ce40ed1a046e80c018009d7d312210000d3d261ea03d02ce50ed1a046e80c01d261ea03d02ce30ed1a046e80c01d261ea0347')
PATCH_OFFSETS = (21, 31, 60, 74, 88)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def decode(code, allow_end=False):
    """Decode the complete frozen method, rejecting every unknown instruction."""
    result = []
    pc = 0
    def u30():
        nonlocal pc
        value = shift = 0
        while True:
            byte = code[pc]; pc += 1
            value |= (byte & 127) << shift; shift += 7
            if not byte & 128:
                return value
    while pc < len(code):
        start = pc; op = code[pc]; pc += 1; args = []
        if op in (0x66, 0x61, 0x80, 0x2c, 0x5e, 0x60, 0x68, 0x25, 0x62, 0x63, 0xc2):
            args = [u30()]
        elif op in (0x46, 0x4f, 0x4e):
            args = [u30(), u30()]
        elif op == 0x24:
            args = [int.from_bytes(code[pc:pc+1], 'little', signed=True)]; pc += 1
        elif op in range(0x0c, 0x1b):
            args = [pc+3+int.from_bytes(code[pc:pc+3], 'little', signed=True)]; pc += 3
        elif op not in (0x09, 0x20, 0x26, 0x27, 0x29, 0x2a, 0x30, 0x47, 0x73, 0x87, 0xa0, 0xd0, 0xd1, 0xd2, 0xd3, 0xd5, 0xd6, 0xd7):
            raise ValueError(('Unexpected opcode', start, hex(op)))
        result.append((start, op, args, pc))
    starts = {x[0] for x in result}
    for _, op, args, _ in result:
        if op in range(0x0c, 0x1b):
            assert args[0] in starts or (allow_end and args[0] == len(code))
    return result


def simulate_initial_extra(abc, code, index):
    """Execute configUI's exact index>11 block, preserving surrounding code."""
    clips = {f'{prefix}{i}': {'visible': False}
             for i in range(24) for prefix in ('slot_', 'itenbg_', 'slot_bg_')}
    local = [None] * 10
    local[0] = {'clips': clips}; local[2] = index; local[3] = clips[f'slot_bg_{index}']
    stack = []; pc = 0; effects = []
    instructions = {x[0]:x for x in decode(code, True)}
    while pc < len(code):
        _,op,args,next_pc = instructions[pc]
        if op in (0xd0,0xd2,0xd3):stack.append(local[op-0xd0])
        elif op == 0x24:stack.append(args[0])
        elif op in (0x26,0x27):stack.append(op == 0x26)
        elif op == 0x2c:stack.append(abc.strings[args[0]])
        elif op == 0x62:stack.append(local[args[0]])
        elif op == 0x63:local[args[0]]=stack.pop()
        elif op == 0x2a:stack.append(stack[-1])
        elif op == 0x80:pass
        elif op == 0xa0:
            right,left=stack.pop(),stack.pop();stack.append(str(left)+str(right))
        elif op == 0x46:
            assert abc.mn(args[0]) == 'getChildByName' and args[1] == 1
            name,obj=stack.pop(),stack.pop();stack.append(obj['clips'].get(name))
        elif op == 0x61:
            assert abc.mn(args[0]) == 'visible'
            value,obj=stack.pop(),stack.pop();obj['visible']=value;effects.append(value)
        elif op == 0x0e:
            right,left=stack.pop(),stack.pop()
            if not left > right:next_pc=args[0]
        elif op == 0x12:
            if stack.pop() is None:next_pc=args[0]
        else:raise AssertionError(('unexpected init-block opcode',hex(op),pc))
        pc=next_pc
    assert not stack
    return clips,effects


def simulate(abc, code, index, native_visible, cached, missing_slot=False):
    """Bounded independent execution of the exact visibility method only."""
    clips = {f'{prefix}{i}': {'visible': False}
             for i in range(24) for prefix in ('slot_', 'itenbg_', 'slot_bg_')}
    if cached is True:
        for prefix in ('slot_', 'itenbg_', 'slot_bg_'):
            clips[f'{prefix}{index+12}']['visible'] = True
    if missing_slot:
        clips.pop(f'slot_{index+12}', None)
    owner = {'boolSlot': {index: cached}, 'clips': clips}
    local = [owner, index, native_visible, None]
    stack = []; pc = 0; steps = 0; effects = []
    instructions = {x[0]: x for x in decode(code)}
    def dynamic(k):
        return abc.multinames[k]['kind'] in (0x1b, 0x1c)
    while True:
        steps += 1
        assert steps <= 100
        _, op, args, pc_next = instructions[pc]
        if 0xd0 <= op <= 0xd3:
            stack.append(local[op-0xd0])
        elif op in (0xd5, 0xd7):
            local[op-0xd4] = stack.pop()
        elif op == 0x30:
            stack.pop()  # one initial scope push
        elif op == 0x20:
            stack.append(None)
        elif op == 0x26:
            stack.append(True)
        elif op == 0x24:
            stack.append(args[0])
        elif op == 0x2c:
            stack.append(abc.strings[args[0]])
        elif op == 0x80:
            pass  # DisplayObject coercion; fake objects already have this shape
        elif op == 0x73:
            stack.append(int(stack.pop()))
        elif op == 0xa0:
            right, left = stack.pop(), stack.pop()
            stack.append(str(left)+str(right) if isinstance(left, str) else left+right)
        elif op == 0x66:
            if dynamic(args[0]):
                key = stack.pop(); obj = stack.pop(); stack.append(obj.get(key))
            else:
                obj = stack.pop(); stack.append(obj[abc.mn(args[0])])
        elif op == 0x61:
            value = stack.pop()
            key = stack.pop() if dynamic(args[0]) else abc.mn(args[0])
            obj = stack.pop(); obj[key] = value; effects.append((key, value))
        elif op == 0x46:
            assert abc.mn(args[0]) == 'getChildByName' and args[1] == 1
            name = stack.pop(); obj = stack.pop(); stack.append(obj['clips'].get(name))
        elif op == 0x0f:
            right, left = stack.pop(), stack.pop()
            if not left >= right:
                pc_next = args[0]
        elif op == 0x12:
            if not stack.pop():
                pc_next = args[0]
        elif op == 0x13:
            right, left = stack.pop(), stack.pop()
            if type(left) is type(right) and left == right:
                pc_next = args[0]
        elif op == 0x47:
            assert not stack
            return owner, effects, steps
        pc = pc_next


def build(args):
    repo = Path(__file__).resolve().parents[3]
    sys.path.insert(0, str(repo/'Server/Tools/WsSettingsSync'))
    import ws_settings_sync as crypto
    original = args.input.read_bytes()
    assert digest(original) == EXPECTED_PACKAGE, 'Input does not match frozen WS Skillbar package'
    tables = crypto.load_tables(args.keys, None)
    plain = crypto.decrypt(original, tables)
    gfx = plain.find(b'GFX')
    assert gfx >= 0
    size = struct.unpack_from('<I', plain, gfx+4)[0]
    swf = plain[gfx:gfx+size]
    tags = swf_tags(swf)
    abc_tags = [x for x in tags if x[0] == 82]
    assert len(abc_tags) == 1
    _, _, body_start, body_size = abc_tags[0]
    abc_start = swf.index(0, body_start+4)+1
    original_abc = swf[abc_start:body_start+body_size]
    abc = ABC(original_abc)
    methods = [m for m, names in abc.labels.items() if 'ActionBar.UCShowExtraSlot' in names]
    assert methods == [1120]
    body = next(b for b in abc.bodies if b['method'] == methods[0])
    assert body['code'] == EXPECTED_CODE and len(body['code']) == 93
    assert not body['exceptions'] and not body['traits']
    instructions = decode(body['code'])
    assert tuple(pc for pc, op, _, _ in instructions if op == 0xd2) == PATCH_OFFSETS
    assert len(abc.methods[1120]['params']) == 2
    newcode = bytearray(body['code'])
    for offset in PATCH_OFFSETS:
        newcode[offset] = 0x26  # getlocal2 -> pushtrue; both +1 Boolean stack value
    revised = decode(newcode)
    assert [x[0] for x in instructions] == [x[0] for x in revised]
    assert [(x[0], x[2]) for x in instructions if x[1] in (0x0f,0x12,0x13)] == [(x[0], x[2]) for x in revised if x[1] in (0x0f,0x12,0x13)]
    candidate = bytearray(plain)
    changes = [gfx+abc_start+body['code_offset']+offset for offset in PATCH_OFFSETS]
    for offset in changes:
        assert candidate[offset] == 0xd2
        candidate[offset] = 0x26
    init_cases=[]
    init_offsets=[]
    if args.show_initial_empty:
        assert abc.labels[1104] == ['ActionBar.configUI']
        init = next(b for b in abc.bodies if b['method'] == 1104)
        assert init['length'] == 542 and not init['exceptions'] and not init['traits']
        decoded_init = decode(init['code'])
        assert init['code'][313:320] == bytes.fromhex('d2240b0e370000')
        init_offsets=[321,346,371]
        assert all(any(pc==offset and op==0x27 for pc,op,_,_ in decoded_init) for offset in init_offsets)
        new_init=bytearray(init['code'])
        for offset in init_offsets:
            new_init[offset]=0x26
            package_offset=gfx+abc_start+init['code_offset']+offset
            assert candidate[package_offset]==0x27
            candidate[package_offset]=0x26;changes.append(package_offset)
        assert [(pc,args) for pc,op,args,_ in decoded_init if op in range(0x0c,0x1b)] == [(pc,args) for pc,op,args,_ in decode(new_init) if op in range(0x0c,0x1b)]
        for index in range(24):
            old_clips,old_effects=simulate_initial_extra(abc,init['code'][313:375],index)
            new_clips,new_effects=simulate_initial_extra(abc,new_init[313:375],index)
            if index<12:
                assert not old_effects and not new_effects and old_clips==new_clips
            else:
                assert old_effects==[False]*3 and new_effects==[True]*3
                assert all(new_clips[f'{prefix}{index}']['visible'] for prefix in ('slot_','itenbg_','slot_bg_'))
            init_cases.append({'index':index,'originalWrites':old_effects,'candidateWrites':new_effects})
    changes.sort()
    assert [i for i,(old,new) in enumerate(zip(plain,candidate)) if old != new] == changes
    candidate = bytes(candidate)
    new_swf = candidate[gfx:gfx+size]
    assert swf_tags(new_swf) == tags
    new_abc = new_swf[abc_start:body_start+body_size]
    verified = ABC(new_abc)
    for old in abc.bodies:
        new = next(b for b in verified.bodies if b['method'] == old['method'])
        assert old['length'] == new['length']
        if old['method'] not in ([1104,1120] if args.show_initial_empty else [1120]):
            assert old == new
    cases = []
    for index in range(12):
        for native_visible in (False, True):
            for cached in (None, False, True):
                owner, effects, steps = simulate(abc, newcode, index, native_visible, cached)
                assert owner['boolSlot'][index] is True
                for name in (f'slot_{index+12}', f'itenbg_{index+12}', f'slot_bg_{index+12}'):
                    assert owner['clips'][name]['visible'] is True
                cases.append({'index':index,'nativeVisible':native_visible,'cache':cached,'writes':len(effects),'steps':steps})
    owner,effects,_ = simulate(abc,newcode,-1,False,False)
    assert not effects
    owner,effects,_ = simulate(abc,newcode,0,False,False,True)
    assert owner['clips']['itenbg_12']['visible'] is False  # missing slot skips its three displays safely
    # Original false-to-false cached call is the regression: it returns without
    # showing anything. The new compare must also use true, not just writes.
    _,effects,_ = simulate(abc,EXPECTED_CODE,0,False,False)
    assert not effects
    inverse = []
    for row in tables:
        inv = bytearray(256)
        for encrypted,value in enumerate(row):
            inv[value] = encrypted
        inverse.append(bytes(inv))
    encrypted = crypto.decrypt(candidate, inverse)
    assert crypto.decrypt(encrypted, tables) == candidate
    assert [i for i,(old,new) in enumerate(zip(original,encrypted)) if old != new] == changes
    out = args.output_dir.resolve()
    assert out != args.input.resolve() and not args.input.resolve().is_relative_to(out)
    out.mkdir(parents=True, exist_ok=True)
    (out/'UI_SkillbarWidget.original.encrypted.upk').write_bytes(original)
    (out/'UI_SkillbarWidget.extra-visible.encrypted.upk').write_bytes(encrypted)
    (out/'UI_SkillbarWidget.extra-visible.plain.upk').write_bytes(candidate)
    report = {'status':'candidate-awaiting-real-Scaleform-test','deployed':False,
              'original_encrypted_sha256':digest(original),'candidate_encrypted_sha256':digest(encrypted),
              'original_plain_sha256':digest(plain),'candidate_plain_sha256':digest(candidate),
              'package_bytes':len(plain),'gfx_offset':gfx,'gfx_bytes':size,'abc_bytes':len(original_abc),
              'method':1120,'name':'ActionBar.UCShowExtraSlot','method_bytes':93,
              'changed_method_code_offsets':PATCH_OFFSETS,'changed_package_offsets':changes,
              'initial_visibility_patched':args.show_initial_empty,'configUI_method':1104 if args.show_initial_empty else None,
              'configUI_changed_code_offsets':init_offsets,'configUI_block_vm_cases':init_cases,
              'modified_methods':[1104,1120] if args.show_initial_empty else [1120],
              'changed_bytes':len(changes),
              'change':'five getlocal2 opcodes -> pushtrue, including cache comparison; optional three configUI extra-only pushfalse -> pushtrue',
              'all_control_flow_offsets_unchanged':True,'all_other_methods_unchanged':True,
              'all_non_abc_tags_unchanged':True,'metadata_unchanged':True,
              'all_other_package_bytes_unchanged':True,'vm_cases':cases,
              'known_boundary':'If cache already true, method retains existing early-return; it does not repair independently hidden clips until native state/cache changes. No slots, abilities or network requests are added.',
              'correction':'Earlier native ABI mismatch hypothesis was retracted: FName global0x1432B0CB8 is CallAsShowExpContainer, actual ExtraSlot is0x1432B0CC0 and already has two parameters.'}
    (out/'extra-slot-validation.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps({k:v for k,v in report.items() if k != 'vm_cases'},ensure_ascii=False,indent=2))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--input', type=Path, required=True)
    parser.add_argument('--keys', type=Path, required=True)
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--show-initial-empty',action='store_true',help='Also show extra slot12..23 in the original configUI initialization block (three additional bytes).')
    build(parser.parse_args())
