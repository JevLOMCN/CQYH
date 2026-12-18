"""Compile only taoist_skills.cpp with production flags, then force-lib."""
from pathlib import Path
import re, subprocess, hashlib, time

base = Path(__file__).resolve().parent
tlog = Path(
    r"D:/1.05/1.05CQYH/CQYH/Server/build/vs2022/NewServer/src/gameworld/gameworld.dir/Debug/gameworld.tlog/CL.command.1.tlog"
)
text = tlog.read_text(encoding="utf-16")
cmd = next(p.strip() for p in text.split("^") if "TAOIST_SKILLS.CPP" in p.upper())
rsp = base / "taoist_only.rsp"
rsp.write_text(cmd, encoding="utf-8")
vcvars = Path(
    r"C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat"
)
cwd = Path(r"D:/1.05/1.05CQYH/CQYH/Server/build/vs2022/NewServer/src/gameworld")
bat = base / "taoist_only.cmd"
bat.write_text(
    "@echo off\n"
    f'call "{vcvars}" -vcvars_ver=14.43 >nul\n'
    f'cd /d "{cwd}"\n'
    f'cl.exe @"{rsp}"\n'
    "exit /b %errorlevel%\n",
    encoding="ascii",
)
result = subprocess.run(["cmd", "/c", str(bat)], capture_output=True)
(base / "taoist_only.log").write_bytes(result.stdout + result.stderr)
print({"cl_exit": result.returncode})
print((result.stdout + result.stderr).decode("gbk", errors="replace")[-800:])
if result.returncode:
    raise SystemExit(result.returncode)
raise SystemExit(subprocess.call(["python", str(base / "force_lib_gameworld.py")]))
