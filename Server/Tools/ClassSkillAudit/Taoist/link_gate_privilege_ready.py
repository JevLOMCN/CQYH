from pathlib import Path
import re, hashlib, subprocess, json, time

base = Path(r"D:/1.05/1.05CQYH/CQYH/Server/Tools/ClassSkillAudit/Taoist")
out_dir = base / f"gate-binary-privilege-ready-{time.strftime('%Y%m%d-%H%M%S')}"
out_dir.mkdir(parents=True, exist_ok=True)
template = (base / "gate-binary-privilege-20261201/gate_full.rsp").read_text(encoding="utf-16")
obj_dir = Path(r"D:/1.05/1.05CQYH/CQYH/Server/build/vs2022/NewServer/src/gateserver/gateserver.dir/Debug")
vcvars = Path(r"C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat")
cwd = Path(r"D:/1.05/1.05CQYH/CQYH/Server/build/vs2022/NewServer/src/gateserver")

# Compile only the changed privilege protocol source.
cl_tlog = Path(
    r"D:/1.05/1.05CQYH/CQYH/Server/build/vs2022/NewServer/src/gateserver/gateserver.dir/Debug/gateserver.tlog/CL.command.1.tlog"
)
cl_text = cl_tlog.read_text(encoding="utf-16")
cl_cmd = None
for part in cl_text.split("^"):
    if "WS_PRIVILEGE_PROTOCOL.CPP" in part.upper().replace("/", "\\"):
        cl_cmd = part.strip()
        break
assert cl_cmd, "missing ws_privilege_protocol CL command"
cl_cmd = re.sub(r'/Yu"[^"]+"', "", cl_cmd)
cl_cmd = re.sub(r'/Fp"[^"]+"', "", cl_cmd)
if "/Y-" not in cl_cmd:
    cl_cmd = cl_cmd.replace("/c ", "/c /Y- /FS ", 1)
rsp_cl = out_dir / "cl.rsp"
rsp_cl.write_text(cl_cmd, encoding="utf-8")
bat_cl = out_dir / "cl.cmd"
bat_cl.write_text(
    "@echo off\n"
    f'call "{vcvars}" -vcvars_ver=14.43 >nul\n'
    f'cd /d "{cwd}"\n'
    f'cl.exe @"{rsp_cl}"\n'
    "exit /b %errorlevel%\n",
    encoding="ascii",
)
cl_result = subprocess.run(["cmd", "/c", str(bat_cl)], capture_output=True)
(out_dir / "cl.log").write_bytes(cl_result.stdout + cl_result.stderr)
assert cl_result.returncode == 0, (cl_result.stdout + cl_result.stderr).decode("gbk", errors="replace")[-1000:]

stem = "gateserver64_d"
args = template
for option, extension in [("OUT", "exe"), ("PDB", "pdb"), ("ILK", "ilk"), ("IMPLIB", "lib")]:
    args, n = re.subn(
        rf'/{option}:"[^"]+"',
        lambda m, o=option, e=extension: f'/{o}:"{out_dir / (stem + "." + e)}"',
        args,
        flags=re.I,
    )
    assert n >= 1, (option, n)
if not re.search(r"/DEBUG\b", args, flags=re.I):
    args = args.replace("/NOLOGO", "/DEBUG /OPT:NOREF /OPT:NOICF /NOLOGO", 1)

# Ensure absolute obj paths still exist and privilege obj is fresh.
objs = re.findall(r'"([^"]+\.obj)"', args, flags=re.I)
assert any(Path(o).name.lower() == "ws_privilege_protocol.obj" for o in objs), objs
for o in objs:
    assert Path(o).exists(), o
priv_obj = obj_dir / "ws_privilege_protocol.obj"
assert priv_obj.stat().st_mtime >= time.time() - 600, priv_obj.stat().st_mtime

rsp = out_dir / "gate_full.rsp"
rsp.write_text(args, encoding="utf-16")
cmd = out_dir / "link.cmd"
cmd.write_text(
    "@echo off\n"
    f'call "{vcvars}" -vcvars_ver=14.43 >nul\n'
    f'cd /d "{cwd}"\n'
    f'link.exe @"{rsp}"\n'
    "exit /b %errorlevel%\n",
    encoding="ascii",
)
result = subprocess.run(["cmd", "/c", str(cmd)], capture_output=True)
(out_dir / "link.log").write_bytes(result.stdout + result.stderr)
exe = out_dir / "gateserver64_d.exe"
ok = result.returncode == 0 and exe.exists()
manifest = {
    "success": ok,
    "exit_code": result.returncode,
    "output": str(exe),
    "output_sha256": hashlib.sha256(exe.read_bytes()).hexdigest() if exe.exists() else None,
    "size": exe.stat().st_size if exe.exists() else None,
    "objs": len(objs),
    "note": "encode g2c_sync_equip_title -> WS83; full 27-obj gate link",
}
(out_dir / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
print(json.dumps(manifest, indent=2))
print((result.stdout + result.stderr).decode("gbk", errors="replace")[-1500:])
raise SystemExit(0 if ok else 1)
