import tempfile
import unittest
from pathlib import Path

import ws_settings_sync as sync
import prepare_entry_settings as entry


class SettingsSyncTests(unittest.TestCase):
    def test_positional_cipher_uses_file_position_beyond_one_page(self):
        tables = [bytes((value + position) & 255 for value in range(256))
                  for position in range(256)]
        plain = bytes(range(256)) * 257 + b"\x00\xff"
        encrypted = bytes((value - (offset & 255)) & 255
                          for offset, value in enumerate(plain))
        self.assertEqual(sync.decrypt(encrypted, tables), plain)

    def test_merge_keeps_server_fields_native_rows_and_chinese(self):
        src = sync.parse_table("ID\tName\tServerValue\r\nBoth\tClient\tBoth\r\n1\t中文名称\t999\r\n3\t新ID\t888\r\n")
        dst = sync.parse_table("ID\tName\tServerValue\tExtra\r\nBoth\tClient\tServer\tServer\r\n1\tEnglish\t7\t42\r\n2\tNative\t8\t43\r\n")
        merged, report = sync.merge_table("example.txt", src, dst)
        self.assertEqual(merged.rows, [["1", "中文名称", "7", "42"], ["2", "Native", "8", "43"]])
        self.assertEqual(report["client_ids_not_added"], [["3"]])
        self.assertTrue(report["full_sync_blocked"])

    def test_conflicting_duplicate_is_not_last_wins(self):
        src = sync.parse_table("ID\tName\n1\t甲\n1\t乙\n2\t丙\n2\t丙\n")
        dst = sync.parse_table("ID\tName\n1\tKeep\n2\tOld\n")
        merged, report = sync.merge_table("example.txt", src, dst)
        self.assertEqual(merged.rows, [["1", "Keep"], ["2", "丙"]])
        self.assertEqual(report["identical_source_duplicates_collapsed"], 1)
        self.assertEqual(report["conflicting_source_keys_not_applied"][0]["key"], ["1"])
        self.assertTrue(report["full_sync_blocked"])

    def test_target_duplicate_and_real_zero_are_preserved(self):
        src = sync.parse_table("SceneID\tName\nBoth\tBoth\n0\t零\n1\t一\n")
        dst = sync.parse_table("SceneID\tName\nBoth\tBoth\n0\tZero\n1\tA\n1\tB\n")
        merged, report = sync.merge_table("scene.txt", src, dst)
        self.assertEqual(merged.rows, [["0", "零"], ["1", "一"], ["1", "一"]])
        self.assertEqual(report["duplicate_target_keys_preserved"], [["1"]])

    def test_class_level_composite_key(self):
        src = sync.parse_table("Class\tLevel\tcatMaxHp\n0\t1\t100\n0\t2\t200\n6\t1\t300\n")
        dst = sync.parse_table("Class\tLevel\tcatMaxHp\n0\t1\t1\n0\t2\t2\n6\t1\t3\n")
        merged, _ = sync.merge_table("attributes1.txt", src, dst)
        self.assertEqual([row[2] for row in merged.rows], ["100", "200", "300"])

    def test_unicode_roundtrip_retains_bom_and_quoted_values(self):
        table = sync.parse_table('ID\tName\r\n1\t"中文,名称"\r\n')
        for encoding, bom in (("utf-16", b"\xff\xfe"), ("utf-8-sig", b"\xef\xbb\xbf")):
            with self.subTest(encoding=encoding):
                binary = sync.serialize(table, encoding)
                self.assertTrue(binary.startswith(bom))
                text, actual = sync.decode_text(binary)
                self.assertEqual(actual, encoding)
                self.assertEqual(sync.parse_table(text).rows[0][1], "中文,名称")

    def test_staging_never_writes_inputs(self):
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory)
            client, target, out = [base / name for name in ("client", "server", "out")]
            client.mkdir(); target.mkdir()
            source = "ID\tName\n1\t中文\n".encode("utf-16")
            original = b"ID\tName\n1\tEnglish\n"
            (client / "item.txt").write_bytes(source)
            (target / "item.txt").write_bytes(original)
            tables = [bytes(range(256))] * 256
            report = sync.stage(client, target, out, tables)
            self.assertFalse(report["deployed"])
            self.assertEqual((client / "item.txt").read_bytes(), source)
            self.assertEqual((target / "item.txt").read_bytes(), original)
            self.assertIn("中文", (out / "setting-candidates/item.txt").read_text(encoding="utf-8"))
            with self.assertRaises(ValueError):
                sync.stage(client, target, target / "bad-output", tables)

    def test_entry_overlay_requires_identity_match_and_keeps_seven_classes(self):
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory)
            client = base / "client"
            target = base / "server/bin/commonconfig/setting"
            config = base / "server/bin/globalconfig"
            for folder in (client, target, config):
                folder.mkdir(parents=True)
            def pair(name, source, native):
                (client / name).write_text(source, encoding="utf-8-sig")
                (target / name).write_text(native, encoding="utf-8-sig")
            pair("item.txt", "ID\tName\tType\tSubType\n1\t不应覆盖\tB\tX\n",
                 "ID\tName\tType\tSubType\n1\tKeep\tA\tX\n")
            pair("item_armor.txt", "ID\tName\tType\tSubType\tSubSubType\n999\t木剑\tA\tB\tC\n",
                 "ID\tName\tType\tSubType\tSubSubType\n999\tSword\tA\tB\tC\n")
            headers = "SceneID\tMapDisplayName\tMapName\tMapDescript\tExportMapName\tConfigName\n"
            pair("scene.txt", headers + "142\t边界村\t边界村\t中文\tMir_Pb03\tMir_Pb03\n",
                 headers + "142\tVillage\tVillage\tText\tMir_Pb03\tMir_Pb03\n")
            headers = "Index\tSpellCommonAttribute.ID\tSpellCommonAttribute.Class\tSpellCommonAttribute.RuneSlotID\tSpellCommonAttribute.Description\n"
            pair("spell.txt", headers + "s\t1\t0\t0\t技能说明\n", headers + "s\t1\t0\t0\tSpell\n")
            headers = "AttributeID\tKey\tParam1\tParam2\tTip\n"
            pair("attribute.txt", headers + "1\tA\tB\tC\t属性\n", headers + "1\tA\tB\tC\tAttr\n")
            classes = ["clsWarrior", "clsMage", "clsRogue", "clsArcher", "clsTaoist", "clsSpear", "clsSorcerer"]
            headers = "Class\tLevel\tcatMaxHp\n"
            pair("attributes1.txt", headers + "".join(f"{c}\t1\t100\n" for c in classes),
                 headers + "".join(f"{c}\t1\t1\n" for c in classes))
            headers = "Class\tAttrName\tConstParam\n"
            pair("attributes2.txt", headers + "".join(f"{c}\tcatMaxHp\t1\n" for c in classes[:5]),
                 headers + "".join(f"{c}\tcatMaxHp\t1\n" for c in classes))
            (config / "newroleconfig.lua").write_text("nSceneTempID = 142, nMainHand = 999", encoding="utf-8")
            report = entry.verify_entry(client, target, base / "output")
            item, _ = entry.read(base / "output/setting/item.txt")
            armor, _ = entry.read(base / "output/setting/item_armor.txt")
            self.assertEqual(item.rows[0][1], "Keep")
            self.assertEqual(armor.rows[0][1], "木剑")
            self.assertTrue(report["birth_scene"]["identity_match"])
            self.assertTrue(report["initial_equipment_templates"][0]["type_identity_match"])
            self.assertEqual(report["blocked_full_table_replacements"][0]["missing_ws_classes"], ["clsSorcerer", "clsSpear"])
            self.assertFalse((base / "output/setting/attributes2.txt").exists())


if __name__ == "__main__":
    unittest.main()
