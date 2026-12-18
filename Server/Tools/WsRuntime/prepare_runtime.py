"""Check by default; --prepare explicitly creates an isolated WS runtime layout."""
from __future__ import annotations
import argparse
import configparser
import hashlib
import importlib.util
import json
import os
import ipaddress
import shutil
import subprocess
import sys
import urllib.parse
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
WORKSPACE = REPO.parents[1]
SOURCE_BIN = REPO / "Server/NewServer/bin"
EXECUTABLE_DIRS = ["_GUARD", "balanceserver", "certserver", "dbserver", "gameserver",
                   "gateserver", "loginserver", "manageserver", "nameserver", "dyncodebin64"]
PRIVATE_FILES = ["my.ini", "credentials.json", "mysql-admin.cnf"]


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for part in iter(lambda: f.read(1024 * 1024), b""):
            h.update(part)
    return h.hexdigest()


def json_read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def load_control(runtime):
    if os.name != "nt" or not (runtime / "control.py").exists():
        return None
    spec = importlib.util.spec_from_file_location("ws_owned_control", runtime / "control.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def running_owned(runtime):
    control = load_control(runtime)
    if control is None:
        return []
    return [name for name, record in control.load().get("processes", {}).items() if control.alive(record)]


def ensure_disjoint(runtime, roots):
    for root in roots:
        if runtime == root or runtime.is_relative_to(root) or root.is_relative_to(runtime):
            raise ValueError("Runtime and source inputs must be disjoint")
    if not runtime.is_relative_to(WORKSPACE):
        raise ValueError("Runtime must remain inside the explicitly authorized workspace")


def junction(path, target):
    if os.path.lexists(path):
        if path.resolve() != target.resolve():
            raise ValueError("Existing path has a different target: " + str(path))
        return
    if os.name != "nt":
        raise ValueError("Junction preparation requires Windows")
    def ps(value):
        return "'" + str(value).replace("'", "''") + "'"
    subprocess.run(["powershell.exe", "-NoProfile", "-NonInteractive", "-Command",
                    "New-Item -ItemType Junction -Path " + ps(path) + " -Value " + ps(target) + " | Out-Null"], check=True)


def account_realm(config, area, group):
    candidates = [r for r in config.get("Servers", []) if r.get("Enabled", True)
                  and r.get("AreaId") == area and r.get("GroupId") == group]
    if len(candidates) != 1:
        raise ValueError("Exactly one enabled account realm must match Area/Group")
    key = candidates[0].get("BackendKey", "")
    if not isinstance(key, str) or len(key) < 32 or any(ord(c) < 33 or ord(c) > 126 for c in key):
        raise ValueError("Account realm backend key is missing or too short")
    return candidates[0]


def equipment_registry(client_plaintext, native_settings):
    tool_dir = REPO / "Server/Tools/WsSettingsSync"
    spec = importlib.util.spec_from_file_location("ws_settings_sync", tool_dir / "ws_settings_sync.py")
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    def ids(path):
        table = module.parse_table(module.decode_text(path.read_bytes())[0])
        index = table.headers.index("ID")
        result = set()
        for row in table.rows:
            try:
                ident = int(row[index])
                if 0 < ident <= 0xffffffff:
                    result.add(ident)
            except ValueError:
                pass
        return result
    ws_ids = ids(client_plaintext / "item_armor.txt")
    native_ids = ids(native_settings / "item_armor.txt")
    # Registry answers whether a template is equipment, not whether the client
    # can use it. Use the union to classify native-only retained equipment too.
    return sorted(ws_ids | native_ids), {"ws": len(ws_ids), "native": len(native_ids),
                                        "common": len(ws_ids & native_ids), "union": len(ws_ids | native_ids)}


def check(args):
    runtime = args.runtime.resolve()
    cfg = runtime / "bin/ws-compat.ini"
    ini = configparser.ConfigParser()
    if cfg.exists():
        ini.read(cfg, encoding="utf-8-sig")
    checks = {
        "control": (runtime / "control.py").is_file(),
        "server_wrapper": (runtime / "server.ps1").is_file(),
        "isolated_globalconfig": (runtime / "bin/globalconfig").is_dir()
                                 and (runtime / "bin/globalconfig").resolve() != (args.source_bin / "globalconfig").resolve(),
        "isolated_setting": (runtime / "bin/commonconfig/setting").is_dir()
                            and (runtime / "bin/commonconfig/setting").resolve() != (args.source_bin / "commonconfig/setting").resolve(),
        "private_files": all((runtime / name).is_file() for name in PRIVATE_FILES),
        "mysql_vendor": (runtime / "vendor/mysql-26.10.0-winx64/bin/mysqld.exe").is_file(),
        "ws_config": ini.has_section("WS") and ini.getboolean("WS", "Enabled", fallback=False)
                     and ini.getint("WS", "ListenPort", fallback=0) == args.ws_port
                     and len(ini.get("WS", "BackendKey", fallback="")) >= 32,
        "account_binary": args.account_exe.is_file(),
        "account_config": args.account_config.is_file(),
        "equipment_registry": (runtime / "bin/equipment-template-ids.txt").is_file(),
        "teleport_link_registry": (runtime / "bin/ws-teleport-link-map.txt").is_file(),
        "runtime_layout": (runtime / "runtime-layout.json").is_file(),
        "integrated_commands": all((runtime / name).is_file() for name in
                                   ["ws_runtime.py", "item_binding_index.py", "teleport_link_index.py", "启动WS服务端.cmd", "关闭WS服务端.cmd", "查看WS服务端状态.cmd"]),
    }
    wrapper = runtime / "ws_runtime.py"
    checks["class_availability_wrapper"] = wrapper.is_file() and "--class-availability" in wrapper.read_text(encoding="utf-8-sig")
    checks["class_availability_port_valid"] = 1 <= args.ws_port < 65535
    overlays = args.entry_staging / "approved-entry-settings.json"
    checks["entry_overlay_manifest"] = overlays.is_file()
    if overlays.is_file():
        for item in json_read(overlays).get("approved_overlays", []):
            target = runtime / "bin/commonconfig/setting" / item["file"]
            checks["overlay:" + item["file"]] = target.is_file() and digest(target) == item["overlay_sha256"]
    checks.update({"binary:" + name: (runtime / "bin" / name).is_dir() for name in EXECUTABLE_DIRS})
    return {"mode": "check", "runtime": str(runtime), "ready_layout": all(checks.values()),
            "checks": checks, "owned_running_services": running_owned(runtime),
            "full_settings_sync_complete": False, "secrets_printed": False,
            "class_availability_port": args.ws_port + 1}


def prepare(args):
    runtime, native, source = args.runtime.resolve(), args.native_runtime.resolve(), args.source_bin.resolve()
    ensure_disjoint(runtime, [native, source, REPO / "Server/Tools/WsRuntime"])
    active = running_owned(runtime)
    if active:
        raise ValueError("Preparation refuses to change a running runtime: " + ", ".join(active))
    control_module = load_control(runtime)
    account_record = runtime / "ws-account-process.json"
    if control_module and account_record.exists():
        item = json_read(account_record)
        if control_module.identity(int(item["pid"])) is not None:
            raise ValueError("Preparation refuses to change a runtime with a recorded account process still alive")
    for relative in ("bin", "bin/globalconfig", "bin/commonconfig", "bin/commonconfig/setting"):
        destination = runtime / relative
        if destination.exists() and not destination.resolve().is_relative_to(runtime):
            raise ValueError("Private runtime directory escapes via a junction: " + str(destination))
    # Validate all private inputs and candidates before creating output files.
    config = json_read(args.account_config)
    realm = account_realm(config, args.area, args.group)
    ipaddress.IPv4Address(args.ws_address)
    if not 1 <= args.ws_port < 65535 or not 1 <= args.area <= 255 or not 1 <= args.group <= 255:
        raise ValueError("Invalid WS listen port, Area or Group")
    backend = urllib.parse.urlsplit(config.get("BackendListen", "http://127.0.0.1:8012/"))
    if backend.hostname != "127.0.0.1" or backend.port != 8012:
        raise ValueError("Current WS runtime expects a private loopback backend on port 8012")
    if int(config.get("Listen", "0.0.0.0:8011").rsplit(":", 1)[1]) != 8011:
        raise ValueError("Current WS runtime expects the account main listener on port 8011")
    overlay_manifest = json_read(args.entry_staging / "approved-entry-settings.json")
    for item in overlay_manifest["approved_overlays"]:
        name = item["file"]
        if Path(name).name != name:
            raise ValueError("Overlay manifest contains an unsafe filename")
        if digest(args.entry_staging / "setting" / name) != item["overlay_sha256"]:
            raise ValueError("Overlay candidate no longer matches its approved hash: " + name)
        if digest(source / "commonconfig/setting" / name) != item["native_sha256"]:
            raise ValueError("Native settings changed since approval: " + name)
    ids, counts = equipment_registry(args.client_plaintext, source / "commonconfig/setting")
    for name in PRIVATE_FILES + ["launcher.json", "control.py", "console_signal.py", "console_mode.py", "server.ps1"]:
        if not (native / name).is_file():
            raise ValueError("Missing native runtime input: " + name)
    control = (native / "control.py").read_text(encoding="utf-8-sig")
    original = "BIN=HOME.parent/'1.05CQYH/CQYH/Server/NewServer/bin'"
    if original not in control:
        raise ValueError("Native control.py BIN expression changed; refusing an unverified adaptation")
    runtime.mkdir(parents=True, exist_ok=True)
    binary_root = runtime / "bin"
    binary_root.mkdir(exist_ok=True)
    for name in EXECUTABLE_DIRS:
        junction(binary_root / name, source / name)
    # Copy only root support files. Programs/PDBs remain linked, never copied or overwritten.
    for path in source.iterdir():
        if path.is_file() and (path.suffix.lower() in (".dll", ".lua") or path.name == "nameserver.ini"):
            shutil.copy2(path, binary_root / path.name)
    shutil.copytree(source / "globalconfig", binary_root / "globalconfig", dirs_exist_ok=True)
    common = binary_root / "commonconfig"
    common.mkdir(exist_ok=True)
    for path in (source / "commonconfig").iterdir():
        if path.name == "setting":
            shutil.copytree(path, common / "setting", dirs_exist_ok=True)
        elif path.is_dir():
            junction(common / path.name, path)
        elif path.is_file():
            shutil.copy2(path, common / path.name)
    for item in overlay_manifest["approved_overlays"]:
        shutil.copy2(args.entry_staging / "setting" / item["file"], common / "setting" / item["file"])
    for folder in ("logs", "bin/log", "bin/cache"):
        (runtime / folder).mkdir(parents=True, exist_ok=True)
    junction(runtime / "vendor", native / "vendor")
    for name in PRIVATE_FILES + ["launcher.json", "console_signal.py", "console_mode.py", "server.ps1"]:
        shutil.copy2(native / name, runtime / name)
    (runtime / "control.py").write_text(control.replace(original, "BIN=HOME/'bin'"), encoding="utf-8")
    # Database import is an existing prerequisite, never an action performed here.
    if (native / "database-imported.flag").exists():
        shutil.copy2(native / "database-imported.flag", runtime / "database-imported.flag")
    private_ini = ("[WS]\nEnabled=1\nListenAddress=" + args.ws_address + "\nListenPort=" + str(args.ws_port)
                   + "\nArea=" + str(args.area) + "\nGroup=" + str(args.group)
                   + "\nBackendPort=8012\nBackendKey=" + realm["BackendKey"]
                   + "\nOpeningNode=1\nOpeningDate=2026-11-27\n")
    (binary_root / "ws-compat.ini").write_text(private_ini, encoding="utf-8")
    (binary_root / "equipment-template-ids.txt").write_text("\n".join(map(str, ids)) + "\n", encoding="ascii")
    shutil.copy2(Path(__file__).parent.parent / "WsTeleportSync/ws-teleport-link-map.txt",
                 binary_root / "ws-teleport-link-map.txt")
    map_reference = runtime / "reference/GlobalMapsInfos.upk"
    map_source = args.global_map_source or native / "reference/GlobalMapsInfos.upk"
    if map_source.is_file():
        map_reference.parent.mkdir(parents=True, exist_ok=True)
        if map_source.resolve() != map_reference.resolve():
            shutil.copy2(map_source, map_reference)
    elif not map_reference.is_file():
        raise RuntimeError("Missing teleport provenance asset; pass --global-map-source GlobalMapsInfos.upk")
    layout = {"account_exe": str(args.account_exe.resolve()), "account_config": str(args.account_config.resolve()),
              "realm_id": realm["Id"], "ws_endpoint": f"{args.ws_address}:{args.ws_port}",
              "account_alias": "127.0.0.1:8001", "account_main_port": 8011, "backend_port": 8012,
              "shared_mysql_port": 33360, "native_endpoint_preserved": "127.0.0.1:8701"}
    (runtime / "runtime-layout.json").write_text(json.dumps(layout, ensure_ascii=False, indent=2), encoding="utf-8")
    for name in ["ws_runtime.py", "item_binding_index.py", "teleport_link_index.py", "启动WS服务端.cmd", "关闭WS服务端.cmd", "查看WS服务端状态.cmd"]:
        shutil.copy2(Path(__file__).parent / name, runtime / name)
    (runtime / "entry-settings-deployment.json").write_text(json.dumps({
        "deployed_to_isolated_runtime": True, "files": [r["file"] for r in overlay_manifest["approved_overlays"]],
        "full_sync_complete": False, "equipment_registry": counts}, ensure_ascii=False, indent=2), encoding="utf-8")
    return check(args)


def arguments():
    p = argparse.ArgumentParser(description=__doc__)
    action = p.add_mutually_exclusive_group()
    action.add_argument("--prepare", action="store_true")
    action.add_argument("--check", action="store_true")
    p.add_argument("--runtime", type=Path, default=WORKSPACE / "server-runtime-ws")
    p.add_argument("--native-runtime", type=Path, default=WORKSPACE / "server-runtime")
    p.add_argument("--source-bin", type=Path, default=SOURCE_BIN)
    p.add_argument("--global-map-source", type=Path, help="Exact selected client GMI provenance copy; deployed under runtime/reference")
    p.add_argument("--entry-staging", type=Path, default=WORKSPACE / "server-runtime-ws/entry-settings-staging")
    p.add_argument("--client-plaintext", type=Path, default=WORKSPACE / "server-runtime-ws/settings-staging/client-config-utf8")
    p.add_argument("--account-config", type=Path, default=Path(r"D:\AccountServer\appsettings.json"))
    p.add_argument("--account-exe", type=Path, default=WORKSPACE / "server-runtime/ws-account-server/WsAccountServer.exe")
    p.add_argument("--ws-address", default="10.0.144.46")
    p.add_argument("--ws-port", type=int, default=18701)
    p.add_argument("--area", type=int, default=1)
    p.add_argument("--group", type=int, default=1)
    return p.parse_args()


if __name__ == "__main__":
    args = arguments()
    try:
        result = prepare(args) if args.prepare else check(args)
        print(json.dumps(result, ensure_ascii=True, indent=2))
        sys.exit(0 if result["ready_layout"] else 2)
    except Exception as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
