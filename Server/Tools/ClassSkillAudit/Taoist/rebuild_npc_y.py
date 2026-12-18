from pathlib import Path
import re, subprocess

tlog = Path(
    r"D:/1.05/1.05CQYH/CQYH/Server/build/vs2022/NewServer/src/gameworld/gameworld.dir/Debug/gameworld.tlog/CL.command.1.tlog"
)
text = tlog.read_text(encoding="utf-16")
cmd = None
for part in text.split("^"):
    if "TAOIST_SKILLS.CPP" in part.upper():
        cmd = part.strip()
        break
assert cmd, "taoist_skills.cpp cl line missing"
cmd = re.sub(r"(?i)taoist_skills\.cpp", "npc.cpp", cmd)
cmd = re.sub(r'/Yu"[^"]+"', "", cmd)
cmd = re.sub(r'/Fp"[^"]+"', "", cmd)
if "/Y-" not in cmd:
    cmd = cmd.replace("/c ", "/c /Y- ", 1)
base = Path(__file__).resolve().parent
rsp = base / "npc_y_rebuild.rsp"
rsp.write_text(cmd, encoding="utf-8")
vcvars = Path(
    r"C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat"
)
bat = base / "npc_y_rebuild.cmd"
bat.write_text(
    "@echo off\n"
    f'call "{vcvars}" -vcvars_ver=14.43 >nul\n'
    'cd /d "D:\\1.05\\1.05CQYH\\CQYH\\Server\\build\\vs2022\\NewServer\\src\\gameworld"\n'
    f'cl.exe @"{rsp}"\n'
    "exit /b %errorlevel%\n",
    encoding="ascii",
)
result = subprocess.run(["cmd", "/c", str(bat)], capture_output=True)
log = base / "npc_y_rebuild.log"
log.write_bytes(result.stdout + result.stderr)
print({"exit": result.returncode, "log": str(log)})
print((result.stdout + result.stderr).decode("gbk", errors="replace")[-2000:])
raise SystemExit(result.returncode)
