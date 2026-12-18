"""Conservative CFG checks for emitted instructions, independent of the emulator.

Primary constraint references:
https://raw.githubusercontent.com/adobe/avmplus/master/core/Verifier.cpp
https://raw.githubusercontent.com/adobe/avmplus/master/core/opcodes.tbl

This is not Adobe/Scaleform's complete verifier. Unknown opcodes fail closed.
"""
from collections import deque


def decode(code):
    instructions = {}
    pc = 0
    def u30():
        nonlocal pc
        value = shift = 0
        while True:
            byte = code[pc]; pc += 1
            value |= (byte & 127) << shift; shift += 7
            if not byte & 128:
                assert value < 1 << 30
                return value
            assert shift <= 35
    one = {0x2c, 0x49, 0x56, 0x55, 0x62, 0x63, 0x66, 0x61, 0x68, 0xc2}
    zero = {0x09, 0x30, 0x20, 0x21, 0xa0, 0xa4, 0x73, 0x47} | set(range(0xd0, 0xd8))
    while pc < len(code):
        start = pc; op = code[pc]; pc += 1
        args = []; target = None
        if op in one:
            args = [u30()]
        elif op in {0x46, 0x4f}:
            args = [u30(), u30()]
        elif op == 0x24:
            args = [int.from_bytes(code[pc:pc + 1], "little", signed=True)]; pc += 1
        elif op in {0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19}:
            relative = int.from_bytes(code[pc:pc + 3], "little", signed=True); pc += 3
            target = pc + relative
        else:
            assert op in zero, ("unsupported opcode", hex(op), start)
        assert pc <= len(code)
        instructions[start] = (op, args, pc, target)
    return instructions


def check(abc, method, constructor=False):
    body = next(b for b in abc.bodies if b["method"] == method)
    code = body["code"]
    instructions = decode(code)
    backedges = []
    for start, (op, args, end, target) in instructions.items():
        if target is not None:
            assert target in instructions, ("branch not on instruction boundary", start, target)
            if target <= start:
                # Stronger than Adobe's exception for already-known forward
                # targets: this emitter always provides a real loop label.
                assert code[target] == 0x09, ("backedge target lacks OP_label", method, start, target)
                backedges.append({"from": start, "to": target})
        if op == 0x2c:
            assert 0 < args[0] < len(abc.strings)
        if op in {0x66, 0x61, 0x68, 0x46, 0x4f}:
            assert 0 < args[0] < len(abc.multinames)
    T = lambda name: frozenset([name])
    local = [T("Undefined")] * body["local_count"]
    local[0] = T("This")
    for i, param in enumerate(abc.methods[method]["params"], 1):
        local[i] = T("Array" if abc.mn(param) == "Array" else "Any")
    states = {0: (tuple(), tuple(local), body["init_scope"], not constructor)}
    queue = deque([0]); steps = 0; highest = 0; scopes = set()
    while queue:
        start = queue.popleft(); steps += 1
        assert steps < 10000, "CFG type merge failed to converge"
        op, args, end, target = instructions[start]
        stack, local, scope, super_called = states[start]
        stack, local = list(stack), list(local)
        def pop(n=1):
            assert len(stack) >= n, ("operand stack underflow", method, start, n)
            values = stack[-n:] if n else []
            if n:
                del stack[-n:]
            return values
        def local_index(index):
            assert 0 <= index < body["local_count"], ("local outside frame", index)
            return index
        def property_info(index):
            mn = abc.multinames[index]
            dynamic = int(mn["kind"] in (27, 28))
            return abc.mn(index), dynamic
        if op == 0x09:
            pass
        elif 0xd0 <= op <= 0xd3:
            stack.append(local[local_index(op - 0xd0)])
        elif op == 0x62:
            stack.append(local[local_index(args[0])])
        elif 0xd4 <= op <= 0xd7:
            local[local_index(op - 0xd4)] = pop()[0]
        elif op == 0x63:
            local[local_index(args[0])] = pop()[0]
        elif op == 0x30:
            assert pop()[0] == T("This")
            scope += 1
        elif op == 0x49:
            assert constructor and not super_called
            values = pop(args[0] + 1)
            assert values[0] == T("This")
            super_called = True
        elif op == 0x2c:
            stack.append(T("String"))
        elif op == 0x24:
            stack.append(T("Int"))
        elif op == 0x20:
            stack.append(T("Null"))
        elif op == 0x21:
            stack.append(T("Undefined"))
        elif op == 0x56:
            pop(args[0]); stack.append(T("Array"))
        elif op == 0x55:
            values = pop(args[0] * 2)
            assert all(value == T("String") for value in values[::2]), "newobject names must be String"
            stack.append(T("Object"))
        elif op in {0x46, 0x4f}:
            name, dynamic = property_info(args[0])
            values = pop(args[1] + dynamic + 1)
            if "This" in values[0]:
                assert super_called, "this method call before super constructor"
            assert name in ("split", "push")
            if op == 0x46:
                stack.append(T("Array" if name == "split" else "Int"))
        elif op == 0x66:
            name, dynamic = property_info(args[0]); values = pop(1 + dynamic)
            if "This" in values[0]:
                assert super_called, "this property access before super constructor"
            stack.append(T("Array" if name == "cacheSkillShowArr" else "Int" if name == "length" else "Any"))
        elif op in {0x61, 0x68}:
            name, dynamic = property_info(args[0]); values = pop(2 + dynamic)
            if "This" in values[0]:
                assert super_called
            if name == "cacheSkillShowArr":
                assert values[-1] == T("Array"), "cache must receive an Array"
        elif op == 0xa0:
            values = pop(2)
            stack.append(T("String") if any("String" in v for v in values) else T("Any"))
        elif op == 0xa4:
            pop(2); stack.append(T("Number"))
        elif op == 0x73:
            pop(); stack.append(T("Int"))
        elif op == 0xc2:
            local[local_index(args[0])] = T("Int")
        elif op in {0x11, 0x12}:
            pop()
        elif op in {0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19}:
            pop(2)
        elif op == 0x10:
            pass
        elif op == 0x47:
            assert not stack and super_called
        else:
            raise AssertionError(("unhandled transfer", op))
        highest = max(highest, len(stack)); scopes.add(scope)
        assert highest <= body["max_stack"]
        assert body["init_scope"] <= scope <= body["max_scope"]
        successors = [] if op == 0x47 else [target] if op == 0x10 else [end, target] if target is not None else [end]
        for successor in successors:
            assert successor in instructions, "fallthrough outside method"
            incoming = (tuple(stack), tuple(local), scope, super_called)
            old = states.get(successor)
            if old is None:
                states[successor] = incoming; queue.append(successor)
            else:
                assert len(old[0]) == len(stack), ("stack height mismatch at merge", method, successor)
                assert old[2:] == incoming[2:], ("scope/super mismatch at merge", method, successor)
                merged = (tuple(a | b for a, b in zip(old[0], stack)),
                          tuple(a | b for a, b in zip(old[1], local)), scope, super_called)
                if merged != old:
                    states[successor] = merged; queue.append(successor)
    return {"method": method, "instructions": len(instructions), "reachable_instructions": len(states),
            "backedges_with_real_labels": backedges, "cfg_worklist_steps": steps,
            "max_operand_stack": highest, "scope_depths": sorted(scopes),
            "checks": ["instruction-boundary targets", "real backedge labels", "cpool/local bounds",
                       "all-path stack merges", "scope bounds", "constructor super ordering",
                       "newobject String keys", "Array cache assignment", "no fall-off end"],
            "complete_adobe_or_scaleform_verifier": False}
