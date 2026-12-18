import unittest
from validate_item_dependencies import disabled_socket_fix


class SocketEvidenceTests(unittest.TestCase):
    def test_requires_explicit_disabled_original(self):
        row = {'SocketCountMin': '1', 'SocketCountMax': '0'}
        self.assertTrue(disabled_socket_fix(row, {'SocketChance': '0', 'SocketCountMax': '0'}))
        self.assertFalse(disabled_socket_fix(row, {}))
        self.assertFalse(disabled_socket_fix(row, {'SocketChance': '', 'SocketCountMax': '0'}))
        self.assertFalse(disabled_socket_fix(row, {'SocketChance': '100', 'SocketCountMax': '0'}))

    def test_valid_range_unchanged(self):
        self.assertFalse(disabled_socket_fix({'SocketCountMin': '0', 'SocketCountMax': '0'},
                                            {'SocketChance': '0', 'SocketCountMax': '0'}))


if __name__ == '__main__':
    unittest.main()
