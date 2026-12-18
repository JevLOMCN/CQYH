from pathlib import Path
import subprocess, hashlib, time

base = Path(__file__).resolve().parent
tlog = Path(
    r"D:/1.05/1.05CQYH/CQYH/Server/build/vs2022/NewServer/src/gameworld/gameworld.dir/Debug/gameworld.tlog/Lib.command.1.tlog"
)
text = tlog.read_text(encoding="utf-16")
assert text.startswith("^")
args = "\n".join(text.splitlines()[1:])
rsp = base / "force_lib_gameworld.rsp"
rsp.write_text(args, encoding="utf-16")
vcvars = Path(
    r"C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat"
)
cwd = Path(r"D:/1.05/1.05CQYH/CQYH/Server/build/vs2022/NewServer/src/gameworld")
bat = base / "force_lib_gameworld.cmd"
bat.write_text(
    "@echo off\n"
    f'call "{vcvars}" -vcvars_ver=14.43 >nul\n'
    f'cd /d "{cwd}"\n'
    f'lib.exe @"{rsp}"\n'
    "exit /b %errorlevel%\n",
    encoding="ascii",
)
lib = cwd / "Debug/gameworld_d.lib"
before = hashlib.sha256(lib.read_bytes()).hexdigest() if lib.exists() else None
result = subprocess.run(["cmd", "/c", str(bat)], capture_output=True)
log = base / "force_lib_gameworld.log"
log.write_bytes(result.stdout + result.stderr)
after = hashlib.sha256(lib.read_bytes()).hexdigest()
print(
    {
        "exit": result.returncode,
        "before": before,
        "after": after,
        "changed": before != after,
        "mtime": time.strftime("%H:%M:%S", time.localtime(lib.stat().st_mtime)),
        "log": str(log),
    }
)
print((result.stdout + result.stderr).decode("gbk", errors="replace")[-1000:])
raise SystemExit(result.returncode)
