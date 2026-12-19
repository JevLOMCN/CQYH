import datetime as dt
import json
import tempfile
import types
import unittest
from pathlib import Path
from unittest.mock import patch

import prepare_runtime as prepare
import ws_runtime as runtime


class RuntimeToolsTests(unittest.TestCase):
    def test_stop_clears_record_and_waits_for_http_release(self):
        with tempfile.TemporaryDirectory() as root:
            root = Path(root)
            path = root / "ws-account-process.json"
            path.write_text('{"pid": 33}')
            owners = iter([4, None])
            ctl = types.SimpleNamespace(listener=lambda port: next(owners))
            with patch.object(runtime, "account_alive", side_effect=[True,False,False]), \
                    patch.object(runtime, "account_ports", return_value=[8012]), \
                    patch.object(runtime.subprocess, "run"), patch.object(runtime.time, "sleep") as nap:
                runtime.account_graceful_stop(root, ctl, {})
                self.assertFalse(path.exists())
                nap.assert_called_once()

    def test_recycled_pid_and_foreign_image_not_targeted(self):
        with tempfile.TemporaryDirectory() as root:
            root = Path(root)
            (root / "ws-account-process.json").write_text('{"pid": 33}')
            exe = root / "account" / "WsAccountServer.exe"
            ctl = types.SimpleNamespace(_process_table=lambda: {33:(0,"balanceserver64.exe"),44:(0,exe.name),55:(0,exe.name)},
                identity=lambda pid: {"path":str(exe if pid==55 else root/"other"/exe.name)})
            with patch.object(runtime, "account_image_path", return_value=exe):
                self.assertEqual(runtime.collect_account_pids(root,ctl,{}), [55])

    def test_foreign_guard_member_blocks_stop(self):
        guard = {"pid":100,"identity":{"path":str(Path("runtime/bin/guard.exe").resolve())}}
        ctl = types.SimpleNamespace(load=lambda:{"processes":{"guardserver":guard}}, listener=lambda port:100,
            alive=lambda item:True, guard_snapshot=lambda:{"authenticated":True,"processes":[{"pid":777}]})
        with patch.object(runtime, "layout", return_value={}), patch.object(runtime.subprocess, "run") as run:
            with self.assertRaisesRegex(RuntimeError, "cross-realm"):
                runtime.execute("stop",Path("runtime"),ctl)
            run.assert_not_called()

    def test_port_conflict_reports_owner(self):
        ctl = types.SimpleNamespace(listener=lambda port:12345)
        with patch.object(runtime,"account_ports",return_value=[8011]):
            with self.assertRaisesRegex(RuntimeError,"8011 .*12345"):
                runtime.wait_account_release(ctl,{},0)

    def test_class_display_port_and_start_flag(self):
        config = {"ws_endpoint": "10.0.144.46:18701", "account_alias": "127.0.0.1:8001",
                  "account_main_port": 8011, "backend_port": 8012, "account_exe": "candidate.exe",
                  "account_config": "private.json", "realm_id": "local1"}
        self.assertEqual(runtime.class_availability_port(config), 18702)
        self.assertEqual(runtime.account_ports(config), [8001, 8011, 8012, 18702])
        self.assertIn("--class-availability", runtime.account_arguments(config))
        config["ws_endpoint"] = "127.0.0.1:65535"
        with self.assertRaises(ValueError):
            runtime.class_availability_port(config)

    def test_old_owned_account_without_class_listener_is_not_silently_reused(self):
        control = types.SimpleNamespace(listener=lambda port: None)
        with patch.object(runtime, "record", return_value={"pid": 123}), \
             patch.object(runtime, "account_alive", return_value=True), \
             patch.object(runtime.subprocess, "Popen") as spawn:
            with self.assertRaisesRegex(RuntimeError, "class-display listener"):
                runtime.account_start(Path("runtime"), control, {"ws_endpoint": "127.0.0.1:18701"})
            spawn.assert_not_called()

    def test_account_pid_reuse_is_rejected(self):
        image = str(Path("account.exe").resolve())
        identity = {"path": image, "created": 100}
        control = types.SimpleNamespace(identity=lambda pid: identity)
        self.assertTrue(runtime.account_alive(control, {"pid": 123, "exe": image, "identity": identity}))
        self.assertFalse(runtime.account_alive(control, {"pid": 123, "exe": image,
                                                        "identity": {"path": image, "created": 99}}))
        self.assertFalse(runtime.account_alive(control, {"pid": 123, "exe": "other.exe", "identity": identity}))

    def test_initial_account_record_needs_creation_time(self):
        stamp = dt.datetime(2026, 11, 27, 2, 0, tzinfo=dt.timezone.utc)
        image = str(Path("account.exe").resolve())
        identity = {"path": image, "created": int((stamp.timestamp() + 11644473600) * 10_000_000)}
        control = types.SimpleNamespace(identity=lambda pid: identity)
        self.assertTrue(runtime.account_alive(control, {"pid": 123, "exe": image, "started": stamp.isoformat()}))
        self.assertFalse(runtime.account_alive(control, {"pid": 123, "exe": image,
                                                        "started": (stamp + dt.timedelta(minutes=1)).isoformat()}))

    def test_prepare_refuses_running_services_before_writes(self):
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory)
            target = base / "ws"
            args = types.SimpleNamespace(runtime=target, native_runtime=base / "native", source_bin=base / "bin")
            with patch.object(prepare, "WORKSPACE", base.resolve()), patch.object(prepare, "running_owned", return_value=["gameserver"]):
                with self.assertRaisesRegex(ValueError, "running runtime"):
                    prepare.prepare(args)
            self.assertFalse(target.exists())

    def test_account_config_selection_rejects_ambiguous_or_injected_key(self):
        realm = {"Id": "a", "Enabled": True, "AreaId": 1, "GroupId": 1, "BackendKey": "a" * 32}
        self.assertEqual(prepare.account_realm({"Servers": [realm]}, 1, 1)["Id"], "a")
        with self.assertRaises(ValueError):
            prepare.account_realm({"Servers": [realm, realm]}, 1, 1)
        realm["BackendKey"] = "a" * 32 + "\nEnabled=0"
        with self.assertRaises(ValueError):
            prepare.account_realm({"Servers": [realm]}, 1, 1)

    def test_equipment_registry_is_union_and_excludes_default_ids(self):
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory)
            client, native = base / "client", base / "native"
            client.mkdir(); native.mkdir()
            (client / "item_armor.txt").write_text("ID\tName\n0\tDefault\n100\t甲\n200\t乙\n", encoding="utf-8-sig")
            (native / "item_armor.txt").write_text("ID\tName\n-1\tDefault\n100\tA\n300\tC\n", encoding="utf-8-sig")
            result, counts = prepare.equipment_registry(client, native)
            self.assertEqual(result, [100, 200, 300])
            self.assertEqual(counts, {"ws": 2, "native": 2, "common": 1, "union": 3})

    def test_wrong_existing_junction_destination_is_not_replaced(self):
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory)
            a, b = base / "a", base / "b"
            a.mkdir(); b.mkdir()
            (a / "keep").write_text("unchanged")
            with self.assertRaisesRegex(ValueError, "different target"):
                prepare.junction(a, b)
            self.assertEqual((a / "keep").read_text(), "unchanged")

    def test_foreign_guard_prevents_stopping_shared_mysql(self):
        control = types.SimpleNamespace(load=lambda: {"processes": {"guardserver": {"pid": 888}}},
                                        listener=lambda port: 999, alive=lambda item: True)
        with patch.object(runtime, "layout", return_value={}), patch.object(runtime.subprocess, "run") as run:
            with self.assertRaisesRegex(RuntimeError, "different game stack"):
                runtime.execute("stop", Path("runtime"), control)
            run.assert_not_called()


if __name__ == "__main__":
    unittest.main()
