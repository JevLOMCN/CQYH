"""WS lifecycle: own account process + existing coordinated game control CLI."""
from __future__ import annotations
import argparse
import ctypes as c
import datetime as dt
import importlib.util
import json
import os
import socket
import subprocess
import sys
import time
import traceback
from pathlib import Path


def _path_cf(raw) -> str:
    return str(raw).casefold()


def load_control(runtime):
    spec = importlib.util.spec_from_file_location("ws_runtime_control", runtime / "control.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def layout(runtime):
    p = runtime / "runtime-layout.json"
    if not p.is_file():
        raise RuntimeError("Missing runtime-layout.json; prepare the runtime while services are stopped")
    return normalize_layout(runtime, json.loads(p.read_text(encoding="utf-8-sig")))


def normalize_layout(runtime, config):
    """Rebind account paths to this runtime root (fixes D:\\ vs C:\\ copies on cloud hosts)."""
    out = dict(config)
    local_exe = (runtime / "account" / "WsAccountServer.exe").resolve()
    local_cfg = (runtime / "private" / "appsettings.json").resolve()
    if local_exe.is_file():
        out["account_exe"] = str(local_exe)
    elif "account_exe" in out:
        out["account_exe"] = str(resolve_runtime_path(runtime, out["account_exe"]))
    if local_cfg.is_file():
        out["account_config"] = str(local_cfg)
    elif "account_config" in out:
        out["account_config"] = str(resolve_runtime_path(runtime, out["account_config"]))
    return out


def resolve_runtime_path(runtime, raw):
    p = Path(raw)
    if p.is_file():
        return p.resolve()
    candidate = (runtime / raw).resolve()
    if candidate.is_file():
        return candidate
    return p.resolve() if p.is_absolute() else candidate


def account_image_path(runtime, config):
    local = runtime / "account" / "WsAccountServer.exe"
    if local.is_file():
        return local.resolve()
    return resolve_runtime_path(runtime, config["account_exe"])


def record(runtime):
    path = runtime / "ws-account-process.json"
    return json.loads(path.read_text(encoding="utf-8-sig")) if path.exists() else None


def account_alive(control, item, runtime=None, config=None):
    if not item:
        return False
    current = control.identity(int(item["pid"]))
    if current is None:
        return False
    expected_path = item.get("exe", item.get("identity", {}).get("path", ""))
    if runtime is not None and config is not None:
        expected_path = str(account_image_path(runtime, config))
    else:
        expected_path = str(Path(expected_path).resolve())
    if _path_cf(current["path"]) != _path_cf(expected_path):
        # Stale pid file from another machine/path — do not treat as alive, but process may still run.
        return False
    if "identity" in item:
        return current == item["identity"]
    # Adopt only the initial manually recorded process with matching creation
    # time and image; PID alone is never sufficient for shutdown.
    try:
        started = dt.datetime.fromisoformat(item["started"]).timestamp()
        created = current["created"] / 10_000_000 - 11644473600
        return abs(started - created) < 10
    except (KeyError, ValueError):
        return False


def class_availability_port(config):
    port = int(config["ws_endpoint"].rsplit(":", 1)[1])
    if not 1 <= port < 65535:
        raise ValueError("WS endpoint has no valid port+1 for class display")
    return port + 1


def account_ports(config):
    alias_port = int(config["account_alias"].rsplit(":", 1)[1])
    return list(dict.fromkeys([alias_port, int(config["account_main_port"]),
                               int(config["backend_port"]), class_availability_port(config)]))


def account_arguments(config):
    return [str(config["account_exe"]), "--config", config["account_config"],
            "--ws-endpoint", config["realm_id"] + "=" + config["ws_endpoint"],
            "--listen-alias", config["account_alias"], "--class-availability"]


def kill_pid_tree(pid):
    subprocess.run(["taskkill.exe", "/F", "/T", "/PID", str(int(pid))],
                   capture_output=True, creationflags=subprocess.CREATE_NO_WINDOW)


def account_process_matches_runtime(control, pid, runtime, config):
    ident = control.identity(int(pid))
    if ident is None:
        return False
    image = account_image_path(runtime, config)
    if _path_cf(ident["path"]) == _path_cf(str(image)):
        return True
    try:
        return Path(ident["path"]).resolve().parent == image.parent.resolve()
    except OSError:
        return False


def partition_account_pids(control, pids, runtime, config):
    local, foreign = [], []
    for pid in sorted({int(p) for p in pids}):
        ident = control.identity(int(pid))
        if ident is None:
            foreign.append(pid)
            continue
        if Path(ident["path"]).name.casefold() != "wsaccountserver.exe":
            continue
        if account_process_matches_runtime(control, pid, runtime, config):
            local.append(pid)
        else:
            foreign.append(pid)
    return local, foreign


def _ignored_listener_pid(owner):
    return owner is None or int(owner) in (0, 4)


def port_owned_by_account(control, port, pid):
    owner = control.listener(port)
    if _ignored_listener_pid(owner):
        return control.tcp_open(int(port))
    return int(owner) == int(pid)


def account_listener_owner_ok(control, config, pid):
    pid = int(pid)
    for port in account_ports(config):
        if not port_owned_by_account(control, port, pid):
            return False
    class_port = class_availability_port(config)
    owner = control.listener(class_port)
    if _ignored_listener_pid(owner):
        return control.tcp_open(class_port)
    return int(owner) == pid


def primary_account_pid(control, config, local_pids):
    local = sorted({int(p) for p in local_pids})
    if not local:
        return None
    main = int(config["account_main_port"])
    owner = control.listener(main)
    if owner is not None and int(owner) in local:
        return int(owner)
    if len(local) == 1:
        return local[0]
    return None


def write_account_record(runtime, control, pid, config):
    exe = account_image_path(runtime, config)
    identity = control.identity(int(pid))
    if identity is None:
        raise RuntimeError("Cannot adopt account server PID " + str(pid) + "; process vanished")
    item = {"pid": int(pid), "exe": str(exe.resolve()), "identity": identity,
            "started": dt.datetime.now(dt.timezone.utc).isoformat()}
    (runtime / "ws-account-process.json").write_text(json.dumps(item, indent=2), encoding="utf-8")
    return item


def try_adopt_local_account(runtime, control, config):
    orphans = collect_account_pids(runtime, control, config)
    local, foreign = partition_account_pids(control, orphans, runtime, config)
    if foreign or not local:
        return None
    pid = primary_account_pid(control, config, local)
    if pid is None or not account_listener_owner_ok(control, config, pid):
        return None
    write_account_record(runtime, control, pid, config)
    return pid


def expand_account_kill_set(control, pids):
    """Include WsAccountServer ancestors (conhost/dotnet launcher) so taskkill cannot leave port owners."""
    table = control._process_table()
    out = {int(p) for p in pids}
    for pid in list(out):
        cur = int(pid)
        for _ in range(16):
            row = table.get(cur)
            if not row:
                break
            ppid, name = row
            if not ppid or ppid in out:
                cur = ppid
                continue
            parent = table.get(ppid)
            pname = parent[1] if parent else ""
            if name.casefold() == "wsaccountserver.exe" or pname.casefold() in (
                    "conhost.exe", "dotnet.exe", "cmd.exe", "powershell.exe"):
                out.add(int(ppid))
            if ppid in (0, 4):
                break
            cur = ppid
    return sorted(out)


def account_ports_occupied(control, config):
    occupied = {}
    for port in account_ports(config):
        if control.tcp_open(int(port)):
            owner = control.listener(port)
            occupied[int(port)] = None if _ignored_listener_pid(owner) else int(owner)
    return occupied


def _record_pid_definitely_exited(control, pid):
    """Only ignore a stale PID after Win32 positively confirms termination.

    Access denied, unreadable identity and query failures remain protected.
    """
    import ctypes
    handle = control.k.OpenProcess(0x1000, False, int(pid))
    if not handle:
        return ctypes.get_last_error() == 87  # ERROR_INVALID_PARAMETER: no such PID
    try:
        code = ctypes.c_uint()
        return bool(control.k.GetExitCodeProcess(handle, ctypes.byref(code)) and code.value != 259)
    finally:
        control.k.CloseHandle(handle)


def collect_account_pids(runtime, control, config):
    pids = set()
    item = record(runtime)
    if item and item.get("pid") and not _record_pid_definitely_exited(control, int(item["pid"])):
        pids.add(int(item["pid"]))
    image = account_image_path(runtime, config)
    image_cf = str(image).casefold()
    for port in account_ports(config):
        lp = control.listener(port)
        if lp is not None and int(lp) not in (0, 4):
            pids.add(int(lp))
    table = control._process_table()
    for pid, (ppid, name) in table.items():
        if name.casefold() != "wsaccountserver.exe":
            continue
        ident = control.identity(pid)
        if ident and _path_cf(ident["path"]) == image_cf:
            pids.add(int(pid))
        elif ident and "wsaccountserver.exe" in _path_cf(ident["path"]):
            try:
                if Path(ident["path"]).resolve().parent == image.parent.resolve():
                    pids.add(int(pid))
            except OSError:
                pass
    return sorted(pids)


def collect_account_kill_targets(runtime, control, config):
    return expand_account_kill_set(control, collect_account_pids(runtime, control, config))


def clear_account_record(runtime):
    path = runtime / "ws-account-process.json"
    if path.exists():
        path.unlink()


def account_force_stop(runtime, control, config, seconds=30):
    target_ports = account_ports(config)
    pids = collect_account_kill_targets(runtime, control, config)
    if not pids:
        clear_account_record(runtime)
        print("No WS account server processes found for this runtime.", flush=True)
        return
    print("Force-stopping WS account server tree: " + ", ".join(str(p) for p in pids), flush=True)
    roots = sorted({int(p) for p in pids}, reverse=True)
    for pid in roots:
        try:
            control._terminate_pid(pid)
        except Exception:
            pass
        kill_pid_tree(pid)
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        live = [p for p in roots if control.identity(p) is not None]
        occupied = account_ports_occupied(control, config)
        if not live and not occupied:
            break
        for pid in live:
            kill_pid_tree(pid)
        for port, owner in list(occupied.items()):
            if owner in live:
                kill_pid_tree(owner)
        time.sleep(.25)
    clear_account_record(runtime)
    still_pids = collect_account_pids(runtime, control, config)
    still_ports = account_ports_occupied(control, config)
    if still_pids or still_ports:
        detail = []
        if still_pids:
            detail.append("PIDs " + ", ".join(str(p) for p in still_pids))
        if still_ports:
            detail.append("ports " + ", ".join(f"{port}→{pid}" for port, pid in sorted(still_ports.items())))
        raise RuntimeError("Account ports not released after force stop (" + "; ".join(detail) + ")")
    print("WS account server force stop complete; account ports free: "
          + ", ".join(str(p) for p in target_ports), flush=True)


def account_graceful_stop(runtime, control, config, seconds=30):
    item = record(runtime)
    if not account_alive(control, item, runtime, config):
        if collect_account_pids(runtime, control, config):
            account_force_stop(runtime, control, config, seconds=seconds)
        else:
            clear_account_record(runtime)
        return
    subprocess.run([sys.executable, str(Path(__file__).resolve()), "_signal-account", "--runtime", str(runtime)],
                   check=True, creationflags=subprocess.CREATE_NO_WINDOW)
    deadline = time.monotonic() + seconds
    while account_alive(control, item, runtime, config) and time.monotonic() < deadline:
        time.sleep(.25)
    if account_alive(control, item, runtime, config):
        print("Graceful account shutdown timed out; forcing process tree…", flush=True)
        account_force_stop(runtime, control, config, seconds=seconds)


def status(runtime, control):
    config = layout(runtime)
    item = record(runtime)
    account = account_alive(control, item, runtime, config)
    game = control.status(control.load())
    ports = {str(port): control.listener(port) is not None for port in
             account_ports(config) + [int(config["ws_endpoint"].rsplit(":", 1)[1]), 33360]}
    class_port = class_availability_port(config)
    class_owned = bool(account and control.listener(class_port) == item["pid"])
    return {"ready": bool(account and game["ready"] and all(ports.values()) and class_owned),
            "class_availability": {"port": class_port, "owned_by_account": class_owned,
                                   "gameplay_rpc_enabled": False},
            "account": {"running": account, "pid": item.get("pid") if item else None},
            "game": game, "ports": ports, "ws_endpoint": config["ws_endpoint"],
            "native_endpoint_preserved": config["native_endpoint_preserved"],
            "full_settings_sync_complete": False}


def account_start(runtime, control, config, auto_clean=True):
    item = record(runtime)
    if account_alive(control, item, runtime, config):
        if control.listener(class_availability_port(config)) != item["pid"]:
            raise RuntimeError("Owned WS account server lacks its class-display listener; normal stop/publish/start required")
        print("Reused owned WS account server: PID " + str(item["pid"]), flush=True)
        return
    adopted = try_adopt_local_account(runtime, control, config)
    if adopted is not None:
        print("Adopted local WS account server already listening: PID " + str(adopted), flush=True)
        return
    orphans = collect_account_pids(runtime, control, config)
    if orphans:
        local, foreign = partition_account_pids(control, orphans, runtime, config)
        if foreign:
            raise RuntimeError(
                "Account port(s) owned by foreign process PID(s) "
                + ", ".join(str(p) for p in foreign)
                + "; refusing to kill non-runtime WsAccountServer")
        if auto_clean:
            print("Leftover local WsAccountServer on account ports; auto stop-account --force…", flush=True)
            account_force_stop(runtime, control, config)
            orphans = collect_account_pids(runtime, control, config)
            if orphans:
                raise RuntimeError(
                    "Account port(s) still owned after auto-clean PID(s) "
                    + ", ".join(str(p) for p in orphans))
        else:
            raise RuntimeError(
                "Account port(s) already owned by leftover WsAccountServer PID(s) "
                + ", ".join(str(p) for p in orphans)
                + "; run ws_runtime.py stop-account --force-account or console「强制结束本区账号服」 first")
    # Never stop a foreign service just to acquire its port.
    for port in account_ports(config):
        if control.listener(port) is not None:
            raise RuntimeError(f"Account port {port} is occupied; no existing process was stopped")
    exe = account_image_path(runtime, config)
    cfg = resolve_runtime_path(runtime, config["account_config"])
    if not exe.is_file() or not cfg.is_file():
        raise RuntimeError("Account executable or private config does not exist under this runtime root")
    startup = subprocess.STARTUPINFO()
    startup.dwFlags = subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = 0
    logs = runtime / "logs"
    logs.mkdir(exist_ok=True)
    print("Starting WsAccountServer.exe from " + str(exe.resolve()) + " (cwd=" + str(exe.parent) + ")", flush=True)
    # Retain startup evidence without printing config/password/ticket contents.
    with (logs / "ws-account-stdout.log").open("ab") as stdout, (logs / "ws-account-stderr.log").open("ab") as stderr:
        launch_cfg = dict(config)
        launch_cfg["account_exe"] = str(exe)
        launch_cfg["account_config"] = str(cfg)
        process = subprocess.Popen(account_arguments(launch_cfg),
                                   cwd=exe.parent, stdout=stdout, stderr=stderr,
                                   startupinfo=startup, creationflags=subprocess.CREATE_NEW_CONSOLE)
    print("WsAccountServer.exe process started, PID " + str(process.pid), flush=True)
    identity = control.identity(process.pid)
    if identity is None:
        raise RuntimeError("WS account process exited; inspect its stderr log")
    item = {"pid": process.pid, "exe": str(exe.resolve()), "identity": identity,
            "started": dt.datetime.now(dt.timezone.utc).isoformat()}
    (runtime / "ws-account-process.json").write_text(json.dumps(item, indent=2), encoding="utf-8")
    deadline = time.monotonic() + 30
    while time.monotonic() < deadline:
        if not account_alive(control, item, runtime, config):
            raise RuntimeError(
                "WS account server exited during startup; inspect logs/ws-account-stderr.log "
                "(SocketException 10049 usually means ws_endpoint IP is not bindable on this NIC; "
                "use a local NIC IP, not the elastic public IP)")
        if all(control.listener(port) is not None for port in
               account_ports(config)) and control.listener(class_availability_port(config)) == process.pid:
            print("Started WS account server: PID " + str(process.pid), flush=True)
            return
        time.sleep(.25)
    raise RuntimeError(
        "WS account server did not open its expected ports; inspect logs/ws-account-stderr.log "
        "and confirm ws_endpoint host is a local bindable IP (class-display uses host:WS+1)")


def signal_account(runtime, control):
    config = layout(runtime)
    item = record(runtime)
    if not account_alive(control, item, runtime, config):
        if item and control.identity(int(item["pid"])) is not None:
            raise RuntimeError("Account PID identity changed; refusing to signal it")
        return
    k = c.WinDLL("kernel32", use_last_error=True)
    k.FreeConsole()
    k.AttachConsole.argtypes = [c.c_uint]
    k.SetConsoleCtrlHandler.argtypes = [c.c_void_p, c.c_bool]
    k.GenerateConsoleCtrlEvent.argtypes = [c.c_uint, c.c_uint]
    if not k.AttachConsole(item["pid"]):
        raise c.WinError(c.get_last_error())
    try:
        k.SetConsoleCtrlHandler(None, True)
        if not account_alive(control, item, runtime, config):
            raise RuntimeError("Account identity changed before shutdown signal")
        if not k.GenerateConsoleCtrlEvent(0, 0):
            raise c.WinError(c.get_last_error())
        time.sleep(.5)
    finally:
        k.FreeConsole()


def execute(action, runtime, control, force_account=False, auto_clean_account=True):
    config = layout(runtime)
    force_only = force_account
    if action == "status":
        print(json.dumps(status(runtime, control), ensure_ascii=True, indent=2))
    elif action == "start":
        print("ws_runtime start: validating runtime indexes and launching account server…", flush=True)
        from item_binding_index import prepare as prepare_item_bindings
        prepare_item_bindings(runtime)
        from teleport_link_index import validate as validate_teleport_links
        validate_teleport_links(runtime)
        from ws_quest_teleport_index import validate as validate_quest_teleports
        validate_quest_teleports(
            (Path(__file__).resolve().parent / 'reference/quest.txt'),
            runtime/'bin/commonconfig/setting/quest.txt',
            runtime/'bin/commonconfig/setting/ws_quest_teleports.txt')
        account_start(runtime, control, config, auto_clean=auto_clean_account)
        subprocess.run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                        str(runtime / "server.ps1"), "Start"], check=True, cwd=runtime)
        result = status(runtime, control)
        if not result["ready"]:
            raise RuntimeError("WS entry is not ready; inspect status and logs")
        print("READY: WS " + config["ws_endpoint"] + "; native entry preserved at " + config["native_endpoint_preserved"])
    elif action == "stop":
        state = control.load()
        guard = state.get("processes", {}).get("guardserver")
        live_guard = control.listener(8810)
        if live_guard is not None and not (guard and control.alive(guard) and live_guard == guard["pid"]):
            raise RuntimeError("A different game stack owns Guard; refusing to stop its shared MySQL")
        # Keep the authenticated account backend until the game has drained and
        # saved through Guard. Never replace this with process termination.
        subprocess.run([sys.executable, str(runtime / "control.py"), "stop"], check=True, cwd=runtime)
        account_graceful_stop(runtime, control, config)
        print("WS game saved and stopped; account server stopped.")
    elif action == "stop-account":
        if force_only:
            account_force_stop(runtime, control, config)
        else:
            account_graceful_stop(runtime, control, config)
        print("WS account server stop finished.")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("action", choices=["start", "stop", "status", "stop-account", "_signal-account"])
    default = Path(__file__).resolve().parent
    p.add_argument("--runtime", type=Path, default=default)
    p.add_argument("--force-account", action="store_true",
                   help="With stop-account: skip graceful CTRL+C and kill WsAccountServer process tree")
    p.add_argument("--no-auto-clean-account", action="store_true",
                   help="With start: do not auto force-stop leftover local WsAccountServer zombies")
    args = p.parse_args()
    try:
        if os.name != "nt":
            raise RuntimeError("WS lifecycle currently requires Windows")
        runtime = args.runtime.resolve()
        control = load_control(runtime)
        auto_clean = not args.no_auto_clean_account
        if args.action == "_signal-account":
            signal_account(runtime, control)
        elif args.action == "status":
            execute(args.action, runtime, control, args.force_account, auto_clean)
        else:
            import msvcrt
            # One user-facing lock covers both account + existing game CLI.
            with (runtime / "ws-lifecycle.lock").open("a+b") as lock:
                lock.seek(0)
                if not lock.read(1):
                    lock.write(b"0"); lock.flush()
                lock.seek(0)
                msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
                try:
                    execute(args.action, runtime, control, args.force_account, auto_clean)
                finally:
                    lock.seek(0); msvcrt.locking(lock.fileno(), msvcrt.LK_UNLCK, 1)
    except Exception as error:
        print(str(error), file=sys.stderr)
        formatted = traceback.format_exc()
        if formatted and formatted.strip() != "NoneType: None":
            head = formatted.strip().splitlines()[0]
            print(head, file=sys.stderr)
        sys.exit(1)
