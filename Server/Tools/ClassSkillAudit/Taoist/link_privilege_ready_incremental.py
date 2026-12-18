from pathlib import Path
import re, hashlib, subprocess, json, time

base = Path(r"D:/1.05/1.05CQYH/CQYH/Server/Tools/ClassSkillAudit/Taoist")
out_dir = base / f"binary-privilege-ready-{time.strftime('%Y%m%d-%H%M%S')}"
out_dir.mkdir(parents=True, exist_ok=True)
tlog = Path(
    r"D:/1.05/1.05CQYH/CQYH/Server/build/vs2022/NewServer/src/gameserver/gameserver.dir/Debug/gameserver.tlog/link.command.1.tlog"
)
lines = tlog.read_text(encoding="utf-16").splitlines()
assert lines[0].startswith("^"), lines[0][:40]
args = "\n".join(lines[1:])
stem = "gameserver64_d"
for option, extension in [("OUT", "exe"), ("PDB", "pdb"), ("ILK", "ilk"), ("IMPLIB", "lib")]:
    args, n = re.subn(
        rf'/{option}:"[^"]+"',
        lambda m, o=option, e=extension: f'/{o}:"{out_dir / (stem + "." + e)}"',
        args,
        flags=re.I,
    )
    assert n == 1, (option, n)
# Keep incremental like known-good candidates, and force Debug no-opt-ref.
if not re.search(r"/DEBUG\b", args, flags=re.I):
    args = args.replace("/NOLOGO", "/DEBUG /OPT:NOREF /OPT:NOICF /NOLOGO", 1)
if not re.search(r"/INCREMENTAL\b", args, flags=re.I):
    args = args.replace("/NOLOGO", "/INCREMENTAL /NOLOGO", 1)
rsp = out_dir / "gs.rsp"
rsp.write_text(args, encoding="utf-16")
vcvars = Path(r"C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat")
cwd = Path(r"D:/1.05/1.05CQYH/CQYH/Server/build/vs2022/NewServer/src/gameserver")
cmd = out_dir / "link.cmd"
cmd.write_text(
    "@echo off\n"
    f'call "{vcvars}" -vcvars_ver=14.43 >nul\n'
    f'cd /d "{cwd}"\n'
    f'link.exe @"{rsp}"\n'
    "exit /b %errorlevel%\n",
    encoding="ascii",
)
print("linking", out_dir)
result = subprocess.run(["cmd", "/c", str(cmd)], capture_output=True)
(out_dir / "link.log").write_bytes(result.stdout + result.stderr)
exe = out_dir / "gameserver64_d.exe"
ok = result.returncode == 0 and exe.exists() and exe.stat().st_size > 90_000_000
manifest = {
    "success": ok,
    "exit_code": result.returncode,
    "output": str(exe),
    "output_sha256": hashlib.sha256(exe.read_bytes()).hexdigest() if exe.exists() else None,
    "size": exe.stat().st_size if exe.exists() else None,
    "gameworld_sha256": hashlib.sha256(
        Path(r"D:/1.05/1.05CQYH/CQYH/Server/build/vs2022/NewServer/src/gameworld/Debug/gameworld_d.lib").read_bytes()
    ).hexdigest(),
    "fusion_sha256": hashlib.sha256(
        Path(r"D:/1.05/1.05CQYH/CQYH/Server/build/vs2022/Common/fusion/Debug/fusion_d.lib").read_bytes()
    ).hexdigest(),
    "incremental": True,
    "debug": True,
    "note": "incremental+/DEBUG+/OPT:NOREF privilege GS",
}
(out_dir / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
print(json.dumps(manifest, indent=2))
print((result.stdout + result.stderr).decode("gbk", errors="replace")[-2500:])
raise SystemExit(0 if ok else 1)
