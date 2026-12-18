import types
import unittest

from avm2_cfg_check import check
from patch_login_skills import Code


def abc_for(code, locals_count=2, stack=2):
    return types.SimpleNamespace(
        bodies=[{"method": 0, "code": code, "local_count": locals_count,
                 "max_stack": stack, "init_scope": 0, "max_scope": 1}],
        methods=[{"params": []}], strings=[""], multinames=[None], mn=lambda i: "*")


def constructor():
    return Code().local(0).op(0x30).local(0).op(0x49, 0)


class CFGRegressionTests(unittest.TestCase):
    def test_missing_real_backedge_label_is_rejected(self):
        # Old emitter defect: a self-jump to an opcode that is not OP_label.
        bad = bytes.fromhex("d030d0490010fcffff")
        with self.assertRaisesRegex(AssertionError, "backedge target lacks OP_label"):
            check(abc_for(bad), 0, constructor=True)

    def test_real_loop_labels_and_balanced_flow_are_accepted(self):
        c = constructor().byte(0).store(1).branch(0x10, "test")
        c.label("loop").op(0xc2, 1).label("test").local(1).byte(2).branch(0x15, "loop").op(0x47)
        result = check(abc_for(c.done()), 0, constructor=True)
        self.assertEqual(len(result["backedges_with_real_labels"]), 1)

    def test_inconsistent_branch_stack_is_rejected(self):
        c = constructor().byte(1).branch(0x11, "end").byte(2).label("end").op(0x47)
        with self.assertRaises(AssertionError):
            check(abc_for(c.done()), 0, constructor=True)

    def test_out_of_range_local_is_rejected(self):
        c = constructor().local(3).op(0x47)
        with self.assertRaisesRegex(AssertionError, "local outside frame"):
            check(abc_for(c.done(), locals_count=2), 0, constructor=True)


if __name__ == "__main__":
    unittest.main()
