# -*- coding: utf-8 -*-
"""Compile gs_message_handler (force-include PCH header) and link buyonce GS."""
from __future__ import annotations

import hashlib
import re
import subprocess
from pathlib import Path

repo = Path(r"D:/1.05/1.05CQYH/CQYH")
stage = repo / "Server/Tools/MountGiftMall/binary-buyonce"
stage.mkdir(parents=True, exist_ok=True)
gs_dir = repo / "Server/build/vs2022/NewServer/src/gameserver"
obj_dir = gs_dir / "gameserver.dir/Debug"
cl_tlog = obj_dir / "gameserver.tlog/CL.command.1.tlog"
link_tlog = obj_dir / "gameserver.tlog/link.command.1.tlog"
src = repo / "Server/NewServer/src/gameserver/gs_message_handler.cpp"


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def main():
    lines = cl_tlog.read_text(encoding="utf-16").splitlines()
    cmd = None
    for i, line in enumerate(lines):
        if line.upper().endswith("GS_MESSAGE_HANDLER.CPP") and line.startswith("^"):
            cmd = lines[i + 1]
            break
    if not cmd:
        raise SystemExit("compile command missing")

    # Drop binary PCH use (/Yu /Fp) but keep /FI so types/defines match gameworld.
    cmd2 = re.sub(r'/Yu"?[^"\s]+"?', "", cmd)
    cmd2 = re.sub(r'/Fp"?[^"\s]+"?', "", cmd2)
    if "/Y-" not in cmd2:
        cmd2 = "/Y- " + cmd2

    fo = f'/Fo"{(stage / "gs_message_handler.obj").as_posix()}"'
    cmd2 = re.sub(r'/Fo"?[^"\s]+"?', lambda _m: fo, cmd2, count=1)
    fd = f'/Fd"{(stage / "vc143.pdb").as_posix()}"'
    if re.search(r'/Fd"?[^"\s]+"?', cmd2):
        cmd2 = re.sub(r'/Fd"?[^"\s]+"?', lambda _m: fd, cmd2, count=1)
    else:
        cmd2 = fd + " " + cmd2
    if "/FS" not in cmd2:
        cmd2 = "/FS " + cmd2
    cmd2 = re.sub(r"\s+\S*GS_MESSAGE_HANDLER\.CPP\s*$", "", cmd2, flags=re.I)
    cmd2 = cmd2 + f' "{src}"'

    rsp = stage / "compile_gs_message_handler.rsp"
    rsp.write_text(cmd2, encoding="utf-8")
    bat = stage / "compile.cmd"
    bat.write_text(
        "@echo off\r\n"
        'call "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul\r\n'
        f'cl.exe @"{rsp}"\r\n'
        "exit /b %errorlevel%\r\n",
        encoding="ascii",
    )
    print("compile", flush=True)
    rc = subprocess.call(["cmd", "/c", str(bat)])
    print("compile rc", rc, flush=True)
    obj = stage / "gs_message_handler.obj"
    if not obj.exists():
        raise SystemExit("obj missing")

    link_lines = link_tlog.read_text(encoding="utf-16").splitlines()
    assert link_lines[0].startswith("^")
    args = "\n".join(link_lines[1:])
    stem = "gameserver64_d"
    for option, extension in [("OUT", "exe"), ("PDB", "pdb"), ("ILK", "ilk"), ("IMPLIB", "lib")]:
        pattern = rf'/{option}:"[^"]+"'

        def repl(m, option=option, extension=extension):
            return f'/{option}:"{stage / (stem + "." + extension)}"'

        args, n = re.subn(pattern, repl, args, flags=re.I)
        print("option", option, "n", n, flush=True)

    args2, n = re.subn(
        r"(?:[A-Za-z]:[^\s\"]*[\\/])?(?:GAMESERVER\.DIR\\DEBUG\\)?GS_MESSAGE_HANDLER\.OBJ",
        lambda _m: str(obj),
        args,
        count=1,
        flags=re.I,
    )
    print("obj replace count", n, "sample", str(obj), flush=True)

    link_rsp = stage / "gameserver.rsp"
    link_rsp.write_text(args2, encoding="utf-16")
    link_bat = stage / "link.cmd"
    # Relative lib paths in rsp are resolved from src/gameserver.
    link_bat.write_text(
        "@echo off\r\n"
        'call "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul\r\n'
        f'cd /d "{gs_dir}"\r\n'
        f'link.exe @"{link_rsp}"\r\n'
        "exit /b %errorlevel%\r\n",
        encoding="ascii",
    )
    print("link", flush=True)
    rc = subprocess.call(["cmd", "/c", str(link_bat)])
    print("link rc", rc, flush=True)
    exe = stage / "gameserver64_d.exe"
    print("exe", exe.exists(), exe, flush=True)
    if exe.exists():
        print("sha256", sha256(exe), flush=True)
    else:
        raise SystemExit("link failed")


if __name__ == "__main__":
    main()
