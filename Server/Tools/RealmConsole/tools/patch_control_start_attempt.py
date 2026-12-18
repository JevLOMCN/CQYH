# -*- coding: utf-8 -*-
"""Patch runtime control.py for attempt-scoped MySQL error logs and safer start-db."""
from pathlib import Path
import py_compile
import time

path = Path(r"C:\CQYH2\ws-release-20261201-v2\runtime\control.py")
text = path.read_text(encoding="utf-8")
backup = path.with_suffix(".py.bak-20261201-startattempt")
if not backup.exists():
    backup.write_text(text, encoding="utf-8")
    print("backed up", backup)

old_load = "def load():return json.loads(STATE.read_text()) if STATE.exists() else {'started':time.time(),'processes':{}}"
new_load = """def load():
    if not STATE.exists():
        return {'started':time.time(),'processes':{}}
    return json.loads(STATE.read_text(encoding='utf-8-sig'))"""
if old_load not in text:
    raise SystemExit("load() pattern missing")
text = text.replace(old_load, new_load, 1)

start = text.index("def mysql_error_log_path():")
end = text.index("def parent_process_summary(")
new_block = r'''def mysql_error_log_path():
    configured=read_mysql_ini().get('log-error') or ''
    path=pathlib.Path(configured) if configured else HOME/'logs'/'mysql-error.log'
    return path

def ensure_mysql_error_log_ready():
    """Make sure my.ini log-error resolves to a writable file under this runtime."""
    (HOME/'logs').mkdir(parents=True, exist_ok=True)
    desired=HOME/'logs'/'mysql-error.log'
    ini_path=HOME/'my.ini'
    if not ini_path.is_file():
        return desired
    lines=ini_path.read_text(encoding='utf-8',errors='replace').splitlines()
    changed=False
    found=False
    desired_txt=str(desired).replace('\\','/')
    out=[]
    for raw in lines:
        stripped=raw.strip()
        if stripped.lower().startswith('log-error='):
            found=True
            cur=stripped.split('=',1)[1].strip().strip('"')
            if pathlib.Path(cur).resolve()!=desired.resolve():
                out.append('log-error='+desired_txt); changed=True
            else:
                out.append(raw)
        else:
            out.append(raw)
    if not found:
        inserted=False
        tmp=[]
        for raw in out:
            tmp.append(raw)
            if raw.strip().lower()=='[mysqld]' and not inserted:
                tmp.append('log-error='+desired_txt); inserted=True; changed=True
        out=tmp if inserted else (['log-error='+desired_txt]+out)
        if not inserted: changed=True
    if changed:
        bak=ini_path.with_name('my.ini.bak-logerror-'+time.strftime('%Y%m%d-%H%M%S'))
        bak.write_text('\n'.join(lines)+('\n' if lines else ''),encoding='utf-8')
        ini_path.write_text('\n'.join(out)+'\n',encoding='utf-8')
        print('Corrected my.ini log-error -> '+desired_txt+' (backup '+bak.name+')',flush=True)
    if not desired.exists():
        desired.write_text('',encoding='utf-8')
    return desired

def begin_mysql_start_attempt():
    """Snapshot error-log offset so failures never present stale SHUTDOWN as this attempt."""
    path=ensure_mysql_error_log_ready()
    try: offset=path.stat().st_size if path.is_file() else 0
    except OSError: offset=0
    stamp=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())
    mark={'path':str(path),'offset':offset,'started_at':stamp,'pid':None}
    try:
        with (HOME/'logs'/'mysql-start-attempt.log').open('a',encoding='utf-8') as fh:
            fh.write(stamp+f' begin offset={offset} path={path}\n')
    except OSError: pass
    print(f'MySQL start attempt at {stamp}; error-log offset={offset}; path={path}',flush=True)
    return mark

def dump_mysql_error_log(lines=40, attempt=None):
    if attempt is not None:
        dump_mysql_error_log_for_attempt(attempt, lines=lines)
        return
    path=mysql_error_log_path()
    print('MySQL error log: '+str(path),flush=True)
    if not path.is_file():
        print('MySQL error log missing (mysqld may have exited before opening it). Check my.ini basedir/datadir and vendor\\mysql share files.',flush=True)
        return
    try:
        text=path.read_text(encoding='utf-8',errors='replace').splitlines()
    except OSError as error:
        print('Cannot read MySQL error log: '+str(error),flush=True); return
    if not text:
        print('MySQL error log is empty.',flush=True); return
    print('----- mysql-error.log tail -----',flush=True)
    for line in text[-lines:]:print(line,flush=True)
    print('----- end mysql-error.log -----',flush=True)

def dump_mysql_error_log_for_attempt(attempt, lines=80):
    path=pathlib.Path(attempt.get('path') or mysql_error_log_path())
    offset=int(attempt.get('offset') or 0)
    print('MySQL error log for THIS start-db attempt: '+str(path),flush=True)
    print(f'Attempt started_at={attempt.get("started_at")} launched_pid={attempt.get("pid")} prior_offset={offset}',flush=True)
    if not path.is_file():
        print('ERROR: log-error file was not created by this attempt. mysqld likely died before opening the log, or log-error still points elsewhere.',flush=True)
        return
    try:
        data=path.read_bytes()
    except OSError as error:
        print('Cannot read MySQL error log: '+str(error),flush=True); return
    if len(data)<=offset:
        print('ERROR: mysql-error.log was NOT appended by this attempt (size still %d). Older SHUTDOWN/ready lines below are STALE and must not be treated as this failure.'%len(data),flush=True)
        try:
            stale=data.decode('utf-8',errors='replace').splitlines()[-min(lines,20):]
        except Exception:
            stale=[]
        if stale:
            print('----- STALE mysql-error.log tail (previous sessions only) -----',flush=True)
            for line in stale:print(line,flush=True)
            print('----- end STALE tail -----',flush=True)
        return
    chunk=data[offset:].decode('utf-8',errors='replace')
    new_lines=chunk.splitlines()
    print(f'----- mysql-error.log NEW lines this attempt ({len(new_lines)}) -----',flush=True)
    for line in new_lines[-lines:]:print(line,flush=True)
    print('----- end NEW lines -----',flush=True)

def tcp_open(port):
    try:
        with socket.create_connection(('127.0.0.1',port),timeout=.5):return True
    except OSError:return False
def mysql_port_ready(port):
    return listener(port) is not None or tcp_open(port)
def adopt_mysql_listener(state,port=None):
    """Record the real listening mysqld PID when Windows spawns a child under the launcher."""
    ini=read_mysql_ini()
    port=int(port or ini.get('port') or 33360)
    listen_pid=listener(port)
    if not listen_pid:return
    current=identity(listen_pid)
    if not current:return
    exe=str((HOME/'vendor'/'mysql-26.10.0-winx64'/'bin'/'mysqld.exe').resolve())
    if current['path'].casefold()!=exe.casefold():return
    record=state['processes'].get('mysql')
    if record and record.get('pid')==listen_pid and alive(record):return
    state['processes']['mysql']={'pid':listen_pid,'identity':current}
    save(state)
    print(f'Adopted MySQL listener PID {listen_pid} on port {port}',flush=True)

def recent_mysql_error_text(attempt=None):
    path=pathlib.Path((attempt or {}).get('path') or mysql_error_log_path())
    if not path.is_file():return ''
    try:
        data=path.read_bytes()
    except OSError:return ''
    if attempt is not None:
        offset=int(attempt.get('offset') or 0)
        if len(data)<=offset:return ''
        return data[offset:].decode('utf-8',errors='replace')
    lines=data.decode('utf-8',errors='replace').splitlines()
    start=0
    for i,line in enumerate(lines):
        if 'starting as process' in line or 'MySQL Server - start.' in line:start=i
    return '\n'.join(lines[start:])

def describe_mysql_shutdown_hint(attempt=None):
    recent=recent_mysql_error_text(attempt)
    if not recent:
        if attempt is not None:
            return (' This start-db attempt did not append mysql-error.log — do not trust older ready/SHUTDOWN lines. '
                    'Likely causes: process died before opening log-error, wrong log-error path, or datadir/port conflict.')
        return ''
    if 'Received SHUTDOWN from user root' in recent and 'ready for connections' in recent:
        audit=HOME/'logs'/'mysql-stop-audit.log'
        extra=''
        if audit.is_file():
            try:
                tail=audit.read_text(encoding='utf-8',errors='replace').splitlines()[-3:]
                if tail:extra=' Latest stop audit: '+' | '.join(tail)
            except OSError:pass
        return (' MySQL error log shows THIS attempt became ready then SHUTDOWN from root — '
                'that is control.py stop / ws_runtime stop / 「正常停止」(mysqladmin as root), '
                'not start-db. Do not stop the zone while start-db is running.'+extra)
    return ''

'''
text = text[:start] + new_block + text[end:]

old_launch_port = "port={'certserver':8111,'nameserver':8909,'guardserver':8810}.get(name)\n    if port and (pid:=listener(port)):"
new_launch_port = """port={'certserver':8111,'nameserver':8909,'guardserver':8810}.get(name)
    if name=='mysql':
        try: port=int(read_mysql_ini().get('port') or 33360)
        except Exception: port=33360
    if port and (pid:=listener(port)):"""
if old_launch_port not in text:
    raise SystemExit("launch port pattern missing")
text = text.replace(old_launch_port, new_launch_port, 1)

ws = text.index("def wait_mysql(state,port=None,seconds=180):")
we = text.index("def receive(sock,size):")
wait_new = r'''def wait_mysql(state,port=None,seconds=180,attempt=None,launched_pid=None):
    """Wait until MySQL accepts connections; fail fast if the launched process died."""
    ini=read_mysql_ini()
    port=int(port or ini.get('port') or 33360)
    record=state['processes'].get('mysql')
    exe=HOME/'vendor'/'mysql-26.10.0-winx64'/'bin'/'mysqld.exe'
    if not exe.is_file():
        dump_mysql_error_log(attempt=attempt)
        raise RuntimeError('mysqld.exe missing: '+str(exe))
    basedir=pathlib.Path(ini.get('basedir') or '')
    datadir=pathlib.Path(ini.get('datadir') or '')
    if not basedir.is_dir():
        dump_mysql_error_log(attempt=attempt)
        raise RuntimeError('my.ini basedir does not exist: '+str(basedir)+'; rewrite my.ini to this runtime before start-db')
    if not datadir.is_dir():
        dump_mysql_error_log(attempt=attempt)
        raise RuntimeError('my.ini datadir does not exist: '+str(datadir)+'; prepare data\\mysql or rewrite my.ini')
    share=basedir/'share'
    if not share.is_dir():
        dump_mysql_error_log(attempt=attempt)
        raise RuntimeError('MySQL basedir is incomplete (missing share): '+str(share))
    exe_resolved=str(exe.resolve())
    def owned_listener():
        pid=listener(port)
        if not pid: return None
        current=identity(pid)
        if not current: return None
        if current['path'].casefold()!=exe_resolved.casefold():
            return None
        return pid
    end=time.monotonic()+seconds
    last_alive=True
    while time.monotonic()<end:
        listen_pid=owned_listener()
        if listen_pid is not None:
            print(f'MySQL is accepting connections on 127.0.0.1:{port}',flush=True)
            return
        if launched_pid is not None and mysql_port_ready(port) and owned_listener() is None:
            foreign=listener(port)
            dump_mysql_error_log(attempt=attempt)
            raise RuntimeError(
                f'Port {port} is open but not owned by this release mysqld'
                +(f' (PID {foreign})' if foreign else '')+'.'
                +describe_mysql_shutdown_hint(attempt))
        if launched_pid is None and mysql_port_ready(port):
            print(f'MySQL is accepting connections on 127.0.0.1:{port}',flush=True)
            return
        if record:
            still=alive(record)
            if not still and last_alive:
                child_deadline=time.monotonic()+15
                while time.monotonic()<child_deadline:
                    if owned_listener() is not None:
                        print(f'MySQL is accepting connections on 127.0.0.1:{port}',flush=True)
                        return
                    time.sleep(.25)
                dump_mysql_error_log(attempt=attempt)
                raise RuntimeError(
                    f'MySQL process exited before opening port {port}. '
                    'Inspect THIS attempt mysql-error.log above (bad datadir, incomplete vendor, VC++ runtime, permissions).'
                    +describe_mysql_shutdown_hint(attempt))
            last_alive=still
        time.sleep(.25)
    dump_mysql_error_log(attempt=attempt)
    alive_txt='alive' if record and alive(record) else 'not alive'
    raise RuntimeError(
        f'Port {port} did not open within {seconds}s (recorded mysqld {alive_txt}). '
        'See THIS attempt mysql-error.log above.'+describe_mysql_shutdown_hint(attempt))
'''
text = text[:ws] + wait_new + text[we:]

old_start_db = """    if action=='start-db':
        mysql_exe=HOME/'vendor'/'mysql-26.10.0-winx64'/'bin'/'mysqld.exe'
        if not mysql_exe.is_file():
            dump_mysql_error_log()
            raise RuntimeError('mysqld.exe missing: '+str(mysql_exe)+'; use the full WS release vendor MySQL')
        mysql_args=['--defaults-file='+str(HOME/'my.ini')]+(['--console'] if foreground('mysql') else [])
        launch(state,'mysql',mysql_exe,mysql_args,HOME)
        record=state['processes'].get('mysql')
        if not record or record.get('identity') is None:
            dump_mysql_error_log()
            raise RuntimeError('MySQL failed to stay up right after launch; inspect mysql-error.log')
        wait_mysql(state)
        adopt_mysql_listener(state)
        confirm_mysql_stable(state)"""

new_start_db = """    if action=='start-db':
        mysql_exe=HOME/'vendor'/'mysql-26.10.0-winx64'/'bin'/'mysqld.exe'
        if not mysql_exe.is_file():
            dump_mysql_error_log()
            raise RuntimeError('mysqld.exe missing: '+str(mysql_exe)+'; use the full WS release vendor MySQL')
        attempt=begin_mysql_start_attempt()
        log_path=pathlib.Path(attempt['path'])
        mysql_args=['--defaults-file='+str(HOME/'my.ini'),'--log-error='+str(log_path)]+(['--console'] if foreground('mysql') else [])
        before_pid=listener(int(read_mysql_ini().get('port') or 33360))
        launch(state,'mysql',mysql_exe,mysql_args,HOME)
        record=state['processes'].get('mysql')
        if not record or record.get('identity') is None:
            dump_mysql_error_log(attempt=attempt)
            raise RuntimeError('MySQL failed to stay up right after launch; inspect THIS attempt mysql-error.log')
        attempt['pid']=record.get('pid')
        launched=None if (before_pid and record.get('pid')==before_pid) else record.get('pid')
        wait_mysql(state, attempt=attempt, launched_pid=launched)
        adopt_mysql_listener(state)
        confirm_mysql_stable(state)"""

if old_start_db not in text:
    raise SystemExit("start-db block missing")
text = text.replace(old_start_db, new_start_db, 1)

old_start_mysql = """        mysql_args=['--defaults-file='+str(HOME/'my.ini')]+(['--console'] if foreground('mysql') else [])
        launch(state,'mysql',mysql_exe,mysql_args,HOME)
        record=state['processes'].get('mysql')
        if not record or record.get('identity') is None:
            dump_mysql_error_log()
            raise RuntimeError('MySQL failed to stay up right after launch; inspect mysql-error.log')
        wait_mysql(state)
        adopt_mysql_listener(state)
        confirm_mysql_stable(state)
        launch(state,'certserver',BIN/'certserver/certserver64_d.exe',['/console-visible' if foreground('certserver') else '/console'])"""

new_start_mysql = """        attempt=begin_mysql_start_attempt()
        log_path=pathlib.Path(attempt['path'])
        mysql_args=['--defaults-file='+str(HOME/'my.ini'),'--log-error='+str(log_path)]+(['--console'] if foreground('mysql') else [])
        before_pid=listener(int(read_mysql_ini().get('port') or 33360))
        launch(state,'mysql',mysql_exe,mysql_args,HOME)
        record=state['processes'].get('mysql')
        if not record or record.get('identity') is None:
            dump_mysql_error_log(attempt=attempt)
            raise RuntimeError('MySQL failed to stay up right after launch; inspect THIS attempt mysql-error.log')
        attempt['pid']=record.get('pid')
        launched=None if (before_pid and record.get('pid')==before_pid) else record.get('pid')
        wait_mysql(state, attempt=attempt, launched_pid=launched)
        adopt_mysql_listener(state)
        confirm_mysql_stable(state)
        launch(state,'certserver',BIN/'certserver/certserver64_d.exe',['/console-visible' if foreground('certserver') else '/console'])"""

if old_start_mysql not in text:
    raise SystemExit("start mysql block missing")
text = text.replace(old_start_mysql, new_start_mysql, 1)

# confirm_mysql_stable still calls dump_mysql_error_log() without attempt - OK for race after ready

path.write_text(text, encoding="utf-8")
print("control.py patched", path.stat().st_size)
py_compile.compile(str(path), doraise=True)
print("syntax ok", time.strftime("%H:%M:%S"))
