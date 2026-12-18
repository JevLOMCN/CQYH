# -*- coding: utf-8 -*-
"""Stop runtime, restore buyonce GS, start, verify SHA + READY."""
from __future__ import annotations

import hashlib
import shutil
import subprocess
import sys
import time
from pathlib import Path

PY = sys.executable
RUNTIME = Path(r"D:/1.05/server-runtime-ws")
SRC = Path(r"D:/1.05/1.05CQYH/CQYH/Server/Tools/MountGiftMall/binary-buyonce/gameserver64_d.exe")
DST = Path(r"D:/1.05/1.05CQYH/CQYH/Server/NewServer/bin/gameserver/gameserver64_d.exe")
WANT = "cb64a41f628e97070b6bb7dbb6954a338493709557103dc4c9bc33f31967c8f7"


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def run(args, timeout=900):
    print("RUN", args, flush=True)
    p = subprocess.run(args, cwd=str(RUNTIME), capture_output=True, text=True, timeout=timeout)
    if p.stdout:
        print(p.stdout, flush=True)
    if p.stderr:
        print(p.stderr, file=sys.stderr, flush=True)
    if p.returncode:
        raise SystemExit(f"command failed ({p.returncode}): {args}")
    return p


def main():
    src_sha = sha256(SRC)
    if src_sha.lower() != WANT:
        raise SystemExit(f"buyonce source hash mismatch: {src_sha}")
    run([PY, str(RUNTIME / "ws_runtime.py"), "stop", "--runtime", str(RUNTIME)], timeout=600)
    # brief settle so file unlocks
    for _ in range(30):
        try:
            with DST.open("ab"):
                pass
            break
        except OSError:
            time.sleep(0.5)
    bak = DST.with_suffix(".exe.prebuyonce.bak")
    shutil.copy2(DST, bak)
    shutil.copy2(SRC, DST)
    got = sha256(DST)
    print("DEPLOYED", got, flush=True)
    if got.lower() != WANT:
        raise SystemExit(f"deploy hash mismatch: {got}")
    run([PY, str(RUNTIME / "ws_runtime.py"), "start", "--runtime", str(RUNTIME)], timeout=900)
    got2 = sha256(DST)
    print("AFTER_START", got2, flush=True)
    if got2.lower() != WANT:
        raise SystemExit(f"binary overwritten during start: {got2}")
    print("OK", flush=True)


if __name__ == "__main__":
    main()
