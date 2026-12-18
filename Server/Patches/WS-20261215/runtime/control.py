"""Local CQYH lifecycle with per-service console modes and coordinated guard shutdown."""
import ctypes as c, json, pathlib, socket, struct, subprocess, sys, time, msvcrt, os
HOME=pathlib.Path(__file__).resolve().parent
BIN=HOME/'bin'
STATE=HOME/'processes.json'
DISPLAY_CONFIG=HOME/'launcher.json'
def display_settings():
    settings=json.loads(DISPLAY_CONFIG.read_text(encoding='utf-8-sig')) if DISPLAY_CONFIG.exists() else {}
    mode=settings.get('display_mode','background')
    overrides=settings.get('service_display_modes',{})
    if mode not in ('foreground','background') or not isinstance(overrides,dict) or any(v not in ('foreground','background') for v in overrides.values()):
        raise RuntimeError('launcher.json display_mode must be foreground or background')
    return {'display_mode':mode,'service_display_modes':overrides}
def foreground(service=None):
    settings=display_settings()
    mode=settings['service_display_modes'].get(service,settings['display_mode'])
    return mode=='foreground'
CORE=['manageserver','dbserver','balanceserver','loginserver','gateserver','gameserver']
k=c.WinDLL('kernel32',use_last_error=True)
k.OpenProcess.argtypes=[c.c_uint,c.c_bool,c.c_uint]; k.OpenProcess.restype=c.c_void_p
k.CloseHandle.argtypes=[c.c_void_p]
k.GetExitCodeProcess.argtypes=[c.c_void_p,c.POINTER(c.c_uint)]
k.QueryFullProcessImageNameW.argtypes=[c.c_void_p,c.c_uint,c.c_wchar_p,c.POINTER(c.c_uint)]
k.GetProcessTimes.argtypes=[c.c_void_p]+[c.POINTER(c.c_ulonglong)]*4
psapi=c.WinDLL('psapi',use_last_error=True)
psapi.GetModuleFileNameExW.argtypes=[c.c_void_p,c.c_void_p,c.c_wchar_p,c.c_uint]
def identity(pid):
    handle=k.OpenProcess(0x1000,False,pid)
    if not handle:return None
    try:
        code=c.c_uint()
        if not k.GetExitCodeProcess(handle,c.byref(code)) or code.value!=259:return None
        path=c.create_unicode_buffer(32768); size=c.c_uint(len(path))
        if not k.QueryFullProcessImageNameW(handle,0,path,c.byref(size)):
            # Some surviving processes report ERROR_NOT_READY for their image's
            # device path. Query the loaded main module before declaring them dead.
            readable=k.OpenProcess(0x410,False,pid)
            found=False
            if readable:
                try:found=bool(psapi.GetModuleFileNameExW(readable,None,path,len(path)))
                finally:k.CloseHandle(readable)
            if not found:
                # .NET can recover the loaded-module path when device-path APIs
                # fail for a process surviving a filesystem/device refresh.
                result=subprocess.run(['powershell.exe','-NoProfile','-NonInteractive','-Command',
                    f'[Console]::Write((Get-Process -Id {int(pid)} -ErrorAction Stop).MainModule.FileName)'],
                    capture_output=True,text=True,creationflags=subprocess.CREATE_NO_WINDOW)
                if result.returncode or not result.stdout.strip():return None
                path.value=result.stdout.strip()
            if not k.GetExitCodeProcess(handle,c.byref(code)) or code.value!=259:return None
        times=[c.c_ulonglong() for _ in range(4)]
        if not k.GetProcessTimes(handle,*[c.byref(v) for v in times]):return None
        return {'path':str(pathlib.Path(path.value).resolve()),'created':times[0].value}
    finally:k.CloseHandle(handle)
def _state_io(operation):
    # Windows readers (including the dashboard) may briefly deny rename.
    for attempt in range(31):
        try:
            return operation()
        except OSError as error:
            if getattr(error,'winerror',None) not in (5,32,33):
                raise
            if attempt==30:
                raise RuntimeError('进程状态文件持续被占用或拒绝访问。请关闭重复控制台，检查 runtime 目录和 processes.json、processes.tmp 的只读属性及修改权限。保留状态文件，勿强制结束账号服。') from error
            time.sleep(min(.025*(attempt+1),.2))

def load():
    try:
        text=_state_io(lambda:STATE.read_text(encoding='utf-8-sig'))
    except FileNotFoundError:
        return {'started':time.time(),'processes':{}}
    return json.loads(text)

def recover_pending(state):
    # The caller holds control.lock. Never trust a PID or a saved path alone.
    pending=STATE.with_suffix('.tmp')
    try:
        raw=_state_io(lambda:pending.read_text(encoding='utf-8-sig'))
    except FileNotFoundError:
        return
    try:
        records=json.loads(raw)['processes']
        if not isinstance(records,dict):raise ValueError()
    except (ValueError,KeyError,TypeError) as error:
        raise RuntimeError('processes.tmp 不完整，请先核对本区运行状态，避免重复启动。') from error
    for name in CORE:
        rec=records.get(name)
        if not isinstance(rec,dict) or type(rec.get('pid')) is not int or not 0<rec['pid']<=0xffffffff:
            continue
        expected=(BIN/name/(name+'64.exe')).resolve()
        info=rec.get('identity')
        if not isinstance(info,dict) or info.get('path','').casefold()!=str(expected).casefold():
            continue
        if not alive(rec):continue
        old=state['processes'].get(name)
        if old and old!=rec and alive(old):
            raise RuntimeError('发现本区多个有效的 '+name+' 进程，请先核实，已停止本次操作。')
        if old!=rec:
            state['processes'][name]=rec
            print('已恢复本区进程记录：'+name,flush=True)

def save(state):
    # All writers hold control.lock. Keep a complete recovery record if replace fails.
    temporary=STATE.with_suffix('.tmp')
    payload=json.dumps(state,indent=2)
    _state_io(lambda:temporary.write_text(payload,encoding='utf-8'))
    _state_io(lambda:temporary.replace(STATE))

def listener(port):
    """Return the IPv4 listener PID without opening a probe connection."""
    api=c.WinDLL('iphlpapi',use_last_error=True).GetExtendedTcpTable
    api.argtypes=[c.c_void_p,c.POINTER(c.c_uint),c.c_bool,c.c_uint,c.c_uint,c.c_uint]
    size=c.c_uint()
    result=api(None,c.byref(size),False,2,5,0)
    if result not in (0,122):raise OSError(result,'Cannot inspect TCP listeners')
    for _ in range(4):
        buffer=c.create_string_buffer(size.value)
        result=api(buffer,c.byref(size),False,2,5,0)
        if result==122:continue
        if result:raise OSError(result,'Cannot inspect TCP listeners')
        for index in range(struct.unpack_from('<I',buffer)[0]):
            state,addr,local,remote,remote_port,pid=struct.unpack_from('<6I',buffer,4+index*24)
            if state==2 and socket.ntohs(local & 0xffff)==port:return pid
        return None
    raise RuntimeError('TCP listener table kept changing; retry startup')
def alive(record):
    current=identity(record['pid'])
    return current is not None and current==record['identity']
WIN32_STATUS_DLL_NOT_FOUND=3221225781
_NATIVE_DEBUG_CRT=('MSVCP140D、VCRUNTIME140D、VCRUNTIME140_1D、ucrtbased、MSVCP140D_ATOMIC_WAIT')
_NATIVE_DLL_DIRS={'certserver':'runtime\\bin\\certserver\\','guardserver':'runtime\\bin\\_GUARD\\','gmserver':'runtime\\bin\\gmserver\\'}
def describe_exit_code(name,code):
    unsigned=(code & 0xFFFFFFFF) if isinstance(code,int) and code<0 else code
    if isinstance(code,int) and (unsigned==WIN32_STATUS_DLL_NOT_FOUND or unsigned==0xC0000135):
        where=_NATIVE_DLL_DIRS.get(name)
        if where:
            return (f'{name} 启动失败：缺少调试版 MSVC 运行库/DLL（退出码 {code} / 0x{unsigned:08X} STATUS_DLL_NOT_FOUND）。'
                    f'请整目录覆盖 {where}（含 {_NATIVE_DEBUG_CRT}），勿只拷 exe；'
                    f'与账号服无关，勿因本错误强制结束已成功的账号服。')
        return (f'{name} 缺少 DLL/运行库（0x{unsigned:08X}）；检查进程工作目录内依赖。'
                ' nameserver 等为 Release 构建时请确认目录完整。')
    return f'{name} exited with code {code}; check bin/log before retrying'
def launch(state,name,exe,args=(),cwd=BIN):
    old=state['processes'].get(name)
    if old and alive(old):return
    port={'certserver':8111,'nameserver':8909,'guardserver':8810}.get(name)
    if name=='mysql':
        try: port=int(read_mysql_ini().get('port') or 33360)
        except Exception: port=33360
        # Hard stop: never spawn a second mysqld when the port is taken / pingable.
        if try_adopt_existing_mysql(state, port):
            return
    if port and (pid:=find_port_owner(port) if name=='mysql' else listener(port)):
        current=identity(pid)
        if current and same_mysqld_image(current['path'], exe):
            state['processes'][name]={'pid':pid,'identity':current}
            save(state)
            print(f'Reused existing {name}: PID {pid}, port {port}',flush=True)
            return
        raise RuntimeError(
            f'端口 {port} 已被占用：PID {pid}'+(f' ({current["path"]})' if current else '')+
            '；未停止任何进程。请先结束占用或改端口，禁止双开。')
    # Absolute last check for mysql: port must still be free the instant before Popen.
    if name=='mysql':
        if try_adopt_existing_mysql(state, port):
            return
        if tcp_open(port) or find_port_owner(port):
            # try_adopt should have handled/raised; belt-and-suspenders.
            if try_adopt_existing_mysql(state, port):
                return
            raise RuntimeError(f'launch 前瞬间端口 {port} 已占用，拒绝双开。')
    startup=subprocess.STARTUPINFO(); startup.dwFlags=subprocess.STARTF_USESHOWWINDOW; startup.wShowWindow=5 if foreground(name) else 0
    launch_env=os.environ.copy()
    settings=json.loads(DISPLAY_CONFIG.read_text(encoding='utf-8-sig')) if DISPLAY_CONFIG.exists() else {}
    if name=='gateserver' and settings.get('commerce_enabled') is True:
        launch_env['CQYH_WS_COMMERCE_ENABLED']='1'
    process=subprocess.Popen([str(exe),*args],cwd=cwd,startupinfo=startup,creationflags=subprocess.CREATE_NEW_CONSOLE,env=launch_env)
    state['processes'][name]={'pid':process.pid,'identity':identity(process.pid)}
    save(state)
    print(f'Started {name}: PID {process.pid}',flush=True)
    # MySQL on Windows often keeps a monitor PID while a child owns the listen port.
    # Do not require listener(port)==process.pid here; wait_mysql/adopt_mysql_listener handle it.
    if port and name!='mysql':
        end=time.monotonic()+30
        while time.monotonic()<end:
            if process.poll() is not None:
                raise RuntimeError(describe_exit_code(name,process.returncode))
            if listener(port)==process.pid:return
            time.sleep(.1)
        raise RuntimeError(f'{name} did not acquire its expected port {port}')
def wait_port(port,seconds=30):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        try:
            with socket.create_connection(('127.0.0.1',port),timeout=.5):return
        except OSError:time.sleep(.25)
    raise RuntimeError(f'Port {port} did not open')
def ini_path_text(path):
    """Absolute path for my.ini values. Always forward slashes — MySQL treats \\r \\n \\t as escapes."""
    return str(pathlib.Path(path)).replace('\\','/')
def read_mysql_ini():
    path=HOME/'my.ini'
    values={'port':33360,'basedir':'','datadir':'','log-error':ini_path_text(HOME/'logs'/'mysql-error.log'),'pid-file':ini_path_text(HOME/'mysql.pid')}
    if not path.is_file():return values
    for raw in path.read_text(encoding='utf-8',errors='replace').splitlines():
        line=raw.strip()
        if not line or line[0] in '#;' or '=' not in line:continue
        key,val=line.split('=',1)
        key=key.strip().lower(); val=val.strip().strip('"')
        if key in values:values[key]=int(val) if key=='port' else val
    try:values['port']=int(values['port'])
    except (TypeError,ValueError):values['port']=33360
    return values
def mysql_error_log_path():
    configured=read_mysql_ini().get('log-error') or ''
    path=pathlib.Path(configured) if configured else HOME/'logs'/'mysql-error.log'
    return path

def _mysql_path_value_ok(current, desired):
    """False when current has backslashes/control chars or does not resolve to desired."""
    if not current: return False
    if any(ch in current for ch in ('\\','\r','\n','\t')): return False
    try:
        return pathlib.Path(current).resolve()==pathlib.Path(desired).resolve()
    except OSError:
        return False

def ensure_mysql_ini_paths():
    """Rewrite basedir/datadir/log-error/pid-file to this runtime using forward slashes.

    Windows backslash paths like ...\\runtime\\... are fatal: MySQL option-file parsing turns
    the \\r before 'untime' into CR, so basedir becomes '...\\v2' + CR + 'untime\\...' and
    share/errmsg.sys + ICU paths break.
    """
    (HOME/'logs').mkdir(parents=True, exist_ok=True)
    ini_path=HOME/'my.ini'
    if not ini_path.is_file():
        return False
    release=HOME.parent
    desired={
        'basedir':ini_path_text(HOME/'vendor'/'mysql-26.10.0-winx64'),
        'datadir':ini_path_text(release/'data'/'mysql'),
        'log-error':ini_path_text(HOME/'logs'/'mysql-error.log'),
        'pid-file':ini_path_text(HOME/'mysql.pid'),
    }
    raw=ini_path.read_bytes()
    # Detect CR sitting inside a path value (corrupt file), not just CRLF line endings.
    corrupted=b'basedir=' in raw and (b'\runt' in raw.replace(b'\r\n',b'\n') or b'\\\r' in raw or b'\\r' in raw.lower())
    text=raw.decode('utf-8',errors='replace')
    lines=text.splitlines()
    changed=False
    found={k:False for k in desired}
    out=[]
    for line in lines:
        stripped=line.strip()
        if not stripped or stripped[0] in '#;' or '=' not in stripped:
            out.append(line); continue
        key,val=stripped.split('=',1)
        key_l=key.strip().lower()
        if key_l not in desired:
            out.append(line); continue
        found[key_l]=True
        cur=val.strip().strip('"')
        want=desired[key_l]
        if _mysql_path_value_ok(cur, want):
            # Still normalize slash style to forward if somehow equal after resolve.
            if cur!=want:
                out.append(key_l+'='+want); changed=True
            else:
                out.append(line)
        else:
            out.append(key_l+'='+want); changed=True
    if not any(found.values()) and not any(l.strip().lower()=='[mysqld]' for l in out):
        out=['[mysqld]']+out
    for key,want in desired.items():
        if found[key]: continue
        inserted=False
        tmp=[]
        for raw_line in out:
            tmp.append(raw_line)
            if raw_line.strip().lower()=='[mysqld]' and not inserted:
                tmp.append(key+'='+want); inserted=True; changed=True
        out=tmp if inserted else out+[key+'='+want]
        if not inserted: changed=True
    if not any(l.strip().lower().startswith('mysqlx=') for l in out):
        inserted=False
        tmp=[]
        for raw_line in out:
            tmp.append(raw_line)
            if raw_line.strip().lower()=='[mysqld]' and not inserted:
                tmp.append('mysqlx=OFF'); inserted=True; changed=True
        out=tmp if inserted else out+['mysqlx=OFF']
        if not inserted: changed=True
    if corrupted and not changed:
        # Force rewrite all keys even if Path.resolve happened to succeed on a weird value.
        tmp=[]
        seen=set()
        for raw_line in out:
            stripped=raw_line.strip()
            if stripped and '=' in stripped and stripped[0] not in '#;':
                key=stripped.split('=',1)[0].strip().lower()
                if key in desired and key not in seen:
                    tmp.append(key+'='+desired[key]); seen.add(key); changed=True
                    continue
            tmp.append(raw_line)
        out=tmp
    if changed:
        bak=ini_path.with_name('my.ini.bak-slash-'+time.strftime('%Y%m%d-%H%M%S'))
        bak.write_bytes(raw)
        # LF-only body avoids accidental CR inside values; MySQL accepts LF on Windows.
        ini_path.write_bytes(('\n'.join(out)+'\n').encode('utf-8'))
        print('Corrected my.ini paths to forward-slash layout (backup '+bak.name+'):',flush=True)
        for key,want in desired.items():
            print('  '+key+'='+want,flush=True)
    return changed

def ensure_mysql_error_log_ready():
    """Make sure my.ini log-error resolves to a writable file under this runtime."""
    ensure_mysql_ini_paths()
    (HOME/'logs').mkdir(parents=True, exist_ok=True)
    desired=HOME/'logs'/'mysql-error.log'
    if not desired.exists():
        desired.write_text('',encoding='utf-8')
    return desired

def _win_clear_readonly(path):
    FILE_ATTRIBUTE_READONLY=0x1
    INVALID=0xFFFFFFFF
    if not hasattr(k,'GetFileAttributesW'):
        k.GetFileAttributesW.argtypes=[c.c_wchar_p]; k.GetFileAttributesW.restype=c.c_uint32
        k.SetFileAttributesW.argtypes=[c.c_wchar_p,c.c_uint32]; k.SetFileAttributesW.restype=c.c_bool
    text=str(path)
    attrs=k.GetFileAttributesW(text)
    if attrs!=INVALID and attrs & FILE_ATTRIBUTE_READONLY:
        k.SetFileAttributesW(text,attrs & ~FILE_ATTRIBUTE_READONLY)

def ensure_runtime_bin_log():
    """Guard log purge and g_ReportLog() need writable bin\\log and runtime\\reports."""
    import datetime
    log_root=BIN/'log'
    log_root.mkdir(parents=True,exist_ok=True)
    now=datetime.datetime.now()
    day=log_root/f'{now.year:04d}_{now.month:02d}_{now.day:02d}'
    day.mkdir(parents=True,exist_ok=True)
    reports=HOME/'reports'
    reports.mkdir(parents=True,exist_ok=True)
    for path in (log_root,day,reports):
        _win_clear_readonly(path)
    for child in log_root.iterdir():
        if not child.is_dir():
            continue
        _win_clear_readonly(child)
        for entry in child.iterdir():
            if entry.is_file():
                _win_clear_readonly(entry)
    print(f'Ensured writable bin/log ({day.name}) and {reports}',flush=True)

def same_mysqld_image(listener_path, expected_exe):
    try:
        return pathlib.Path(listener_path).resolve()==pathlib.Path(expected_exe).resolve()
    except OSError:
        return str(listener_path).replace('\\','/').casefold()==str(expected_exe).replace('\\','/').casefold()

def mysqladmin_bin():
    return HOME/'vendor'/'mysql-26.10.0-winx64'/'bin'/'mysqladmin.exe'

def mysqladmin_ping(port):
    """True when this release's mysqladmin can ping 127.0.0.1:port as root."""
    admin=mysqladmin_bin()
    cnf=HOME/'mysql-admin.cnf'
    if not admin.is_file():
        return tcp_open(port)
    cmd=[str(admin)]
    if cnf.is_file():
        cmd.append('--defaults-file='+ini_path_text(cnf))
    cmd += ['--host=127.0.0.1','--port='+str(int(port)),'--user=root','--connect-timeout=2','ping']
    try:
        result=subprocess.run(cmd,capture_output=True,text=True,encoding='utf-8',errors='replace',
                              creationflags=subprocess.CREATE_NO_WINDOW)
    except OSError:
        return tcp_open(port)
    out=(result.stdout or '')+(result.stderr or '')
    return result.returncode==0 and ('mysqld is alive' in out.lower() or 'alive' in out.lower())

def find_port_owner(port):
    """Best-effort PID for an IPv4 listener; retry because the table can race during mysqld fork."""
    port=int(port)
    for _ in range(8):
        pid=listener(port)
        if pid: return pid
        if not tcp_open(port): return None
        time.sleep(.15)
    return listener(port)

def _process_table():
    """PID -> (parent_pid, exe_name) via Toolhelp snapshot."""
    import ctypes.wintypes as wt
    class PROCESSENTRY32W(c.Structure):
        _fields_=[('dwSize',wt.DWORD),('cntUsage',wt.DWORD),('th32ProcessID',wt.DWORD),
                  ('th32DefaultHeapID',c.POINTER(c.c_ulong)),('th32ModuleID',wt.DWORD),
                  ('cntThreads',wt.DWORD),('th32ParentProcessID',wt.DWORD),
                  ('pcPriClassBase',c.c_long),('dwFlags',wt.DWORD),('szExeFile',c.c_wchar*260)]
    CreateToolhelp32Snapshot=k.CreateToolhelp32Snapshot
    CreateToolhelp32Snapshot.argtypes=[wt.DWORD,wt.DWORD]; CreateToolhelp32Snapshot.restype=c.c_void_p
    Process32FirstW=k.Process32FirstW
    Process32FirstW.argtypes=[c.c_void_p,c.POINTER(PROCESSENTRY32W)]; Process32FirstW.restype=c.c_bool
    Process32NextW=k.Process32NextW
    Process32NextW.argtypes=[c.c_void_p,c.POINTER(PROCESSENTRY32W)]; Process32NextW.restype=c.c_bool
    snap=CreateToolhelp32Snapshot(0x2,0)
    if not snap: return {}
    try:
        entry=PROCESSENTRY32W(); entry.dwSize=c.sizeof(PROCESSENTRY32W)
        table={}
        ok=Process32FirstW(snap,c.byref(entry))
        while ok:
            table[int(entry.th32ProcessID)]=(int(entry.th32ParentProcessID),entry.szExeFile)
            ok=Process32NextW(snap,c.byref(entry))
        return table
    finally:
        k.CloseHandle(snap)

def collect_mysql_port_pids(port):
    """Listener PID + mysqld ancestors + mysqld descendants (monitor parent + child)."""
    port=int(port)
    table=_process_table()
    owner=find_port_owner(port)
    related=set()
    if owner:
        related.add(int(owner))
        cur=int(owner)
        for _ in range(8):
            row=table.get(cur)
            if not row: break
            ppid,name=row
            if name.lower()!='mysqld.exe':
                break
            related.add(cur)
            if ppid in table and table[ppid][1].lower()=='mysqld.exe':
                related.add(ppid)
                cur=ppid
                continue
            break
        changed=True
        while changed:
            changed=False
            for pid,(ppid,name) in table.items():
                if name.lower()!='mysqld.exe': continue
                if ppid in related and pid not in related:
                    related.add(pid); changed=True
                if pid in related and ppid in table and table[ppid][1].lower()=='mysqld.exe' and ppid not in related:
                    related.add(ppid); changed=True
        return sorted(related)
    if tcp_open(port):
        return sorted(pid for pid,(ppid,name) in table.items() if name.lower()=='mysqld.exe')
    return []

def _terminate_pid(pid):
    handle=k.OpenProcess(0x0001,False,int(pid))  # PROCESS_TERMINATE
    if not handle:
        return False
    try:
        k.TerminateProcess.argtypes=[c.c_void_p,c.c_uint]
        return bool(k.TerminateProcess(handle,1))
    finally:
        k.CloseHandle(handle)

def force_free_mysql_port(port,seconds=45):
    """Kill every mysqld related to the port (parent monitor + child listener), wait until free.

    Killing only the listener is insufficient: the Windows mysqld monitor parent respawns a child
    and the next start-db hits Bind on 33360 again.
    """
    port=int(port)
    if find_port_owner(port) is None and not tcp_open(port):
        print(f'端口 {port} 当前无监听，无需强制结束。',flush=True)
        return
    pids=collect_mysql_port_pids(port)
    if pids:
        details=[]
        for pid in pids:
            ident=identity(pid)
            details.append(f'{pid}'+(f' ({ident["path"]})' if ident else ''))
        print(f'--force：将结束占用端口 {port} 的进程：'+', '.join(details),flush=True)
    else:
        print(f'--force：端口 {port} 仍占用但未能枚举 PID，将尝试 mysqladmin shutdown 并等待释放。',flush=True)
    admin=mysqladmin_bin(); cnf=HOME/'mysql-admin.cnf'
    if admin.is_file():
        cmd=[str(admin)]
        if cnf.is_file(): cmd.append('--defaults-file='+ini_path_text(cnf))
        cmd += ['--host=127.0.0.1','--port='+str(port),'--user=root','--connect-timeout=3','shutdown']
        try:
            result=subprocess.run(cmd,capture_output=True,text=True,encoding='utf-8',errors='replace',
                                  creationflags=subprocess.CREATE_NO_WINDOW)
            print(f'--force：mysqladmin shutdown 退出码 {result.returncode}',flush=True)
        except OSError as error:
            print(f'--force：mysqladmin shutdown 失败：{error}',flush=True)
        end_grace=time.monotonic()+10
        while time.monotonic()<end_grace:
            if find_port_owner(port) is None and not tcp_open(port):
                print(f'端口 {port} 已通过 mysqladmin 释放。目标 PID：'+(', '.join(str(p) for p in pids) if pids else '（shutdown）'),flush=True)
                return
            time.sleep(.25)
    for pid in list(pids):
        ok=_terminate_pid(pid)
        print(f'--force：TerminateProcess PID {pid} -> {"ok" if ok else "fail"}',flush=True)
    for pid in list(pids):
        try:
            subprocess.run(['taskkill.exe','/F','/T','/PID',str(pid)],capture_output=True,
                           creationflags=subprocess.CREATE_NO_WINDOW)
        except OSError:
            pass
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        owner=find_port_owner(port)
        open_still=tcp_open(port)
        if owner is None and not open_still:
            alive_left=[p for p in pids if identity(p)]
            if not alive_left:
                print(f'端口 {port} 已空闲（无监听且 TCP 不可连）。已清理 PID：'+(', '.join(str(p) for p in pids) if pids else '—'),flush=True)
                return
            print(f'--force：端口已空但仍有残留 PID {alive_left}，继续结束…',flush=True)
            for pid in alive_left:
                _terminate_pid(pid)
                try:
                    subprocess.run(['taskkill.exe','/F','/T','/PID',str(pid)],capture_output=True,
                                   creationflags=subprocess.CREATE_NO_WINDOW)
                except OSError:
                    pass
        else:
            still=collect_mysql_port_pids(port)
            for pid in still:
                if pid not in pids:
                    pids.append(pid)
                    print(f'--force：发现新的占用 PID {pid}，一并结束',flush=True)
                _terminate_pid(pid)
                try:
                    subprocess.run(['taskkill.exe','/F','/T','/PID',str(pid)],capture_output=True,
                                   creationflags=subprocess.CREATE_NO_WINDOW)
                except OSError:
                    pass
        time.sleep(.3)
    still_pids=collect_mysql_port_pids(port)
    still_owner=find_port_owner(port)
    detail=[]
    for pid in still_pids or ([still_owner] if still_owner else []):
        if not pid: continue
        ident=identity(pid)
        detail.append(f'PID {pid}'+(f' {ident["path"]}' if ident else ''))
    raise RuntimeError(
        f'--force 超时：端口 {port} 仍被占用：'+('；'.join(detail) if detail else '（无法解析 PID）')+
        '。请在任务管理器结束全部 mysqld.exe 后重试，或改 my.ini port。未启动新实例。')

def _ping_ok(port,tries=3):
    for i in range(max(1,tries)):
        if mysqladmin_ping(port):
            return True
        if i+1<tries:time.sleep(.25)
    return False

def try_adopt_existing_mysql(state,port=None):
    """If the configured port is already served healthily by this release, adopt and skip launch.

    Must NEVER return False while the port is open — that causes a second mysqld and Bind failures.
    Returns True on adopt; False only when the port is free; raises RuntimeError for foreign/zombie.
    """
    ini=read_mysql_ini()
    port=int(port or ini.get('port') or 33360)
    exe=HOME/'vendor'/'mysql-26.10.0-winx64'/'bin'/'mysqld.exe'
    # Settle briefly: Windows mysqld child may bind a moment after parent spawn / concurrent click.
    port_open=False
    pid=None
    for _ in range(4):
        port_open=tcp_open(port)
        pid=find_port_owner(port)
        if port_open or pid:break
        time.sleep(.12)
    if not port_open and not pid:
        return False
    # Port responds or has a listener — do not launch another mysqld.
    if not exe.is_file():
        raise RuntimeError(
            f'端口 {port} 已有服务在听'+(f'（PID {pid}）' if pid else '')+
            f'，但本区缺少 mysqld.exe：{exe}。请用完整发布包，或先结束占用进程。')
    current=identity(pid) if pid else None
    path=current['path'] if current else (f'PID {pid}' if pid else '（未能解析 PID）')
    same_image=bool(current and same_mysqld_image(current['path'], exe))
    ping_ok=_ping_ok(port)
    # Same-zone mysqld on the port: adopt even if ping is briefly flaky (junction / startup race).
    if same_image:
        state['processes']['mysql']={'pid':pid,'identity':current}
        save(state)
        print(f'已接管：端口 {port} 已由本区 mysqld 监听。',flush=True)
        print(f'  PID {pid}',flush=True)
        print(f'  路径 {current["path"]}',flush=True)
        print('  不再启动第二个实例。',flush=True)
        return True
    if ping_ok:
        # Ping OK with this zone's mysqladmin — treat as this zone even if image path compare failed
        # (junction / short-name / monitor-vs-child quirks). Prefer listener PID when known.
        if current:
            state['processes']['mysql']={'pid':pid,'identity':current}
        elif pid:
            state['processes']['mysql']={'pid':pid,'identity':identity(pid)}
        else:
            # TCP answers but no PID yet — still refuse launch; record placeholder for status.
            state['processes']['mysql']={'pid':0,'identity':None}
        save(state)
        print(f'已接管：端口 {port} mysqladmin ping 成功'+(f'（PID {pid}，{path}）' if pid else '')+'。不再启动第二个实例。',flush=True)
        return True
    # Last resort: any mysqld.exe on this port from this vendor tree name → adopt, never double-launch.
    if current and str(current.get('path','')).lower().endswith('mysqld.exe'):
        vendor_mark='mysql-26.10.0-winx64'
        if vendor_mark in str(current['path']).replace('\\','/').lower() or vendor_mark in str(exe).replace('\\','/').lower():
            # Prefer path containment of this HOME
            home_key=str(HOME.resolve()).replace('\\','/').casefold()
            path_key=str(current['path']).replace('\\','/').casefold()
            if home_key in path_key or 'ws-release-' in path_key or vendor_mark in path_key:
                state['processes']['mysql']={'pid':pid,'identity':current}
                save(state)
                print(f'已接管：端口 {port} 监听进程像本区/发布包 mysqld（PID {pid}）。禁止再 launch。',flush=True)
                return True
    tip=f'端口 {port} 已被占用：{path}'+(f'（PID {pid}）' if pid else '')+'。'
    if pid and (not current or not same_image):
        tip += '这不是本区 vendor\\mysql-26.10.0-winx64\\mysqld，或进程已僵死无法 ping。'
    else:
        tip += '监听存在但 mysqladmin ping 失败，疑似僵死。'
    tip += f'请结束 PID {pid or "?"} 后重试，或在控制台点「结束占用并启动」，或改 my.ini port。不要再启第二个 mysqld。'
    raise RuntimeError(tip)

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
    exe=HOME/'vendor'/'mysql-26.10.0-winx64'/'bin'/'mysqld.exe'
    if not same_mysqld_image(current['path'], exe):
        # Still adopt listener PID when ping works — junction/path compare quirks.
        if not _ping_ok(port,tries=2):
            return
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

def parent_process_summary(pid=None):
    """Best-effort Windows parent chain for stop audit (PID + image name)."""
    target=int(pid or os.getpid())
    try:
        import ctypes.wintypes as wt
        class PROCESSENTRY32W(c.Structure):
            _fields_=[('dwSize',wt.DWORD),('cntUsage',wt.DWORD),('th32ProcessID',wt.DWORD),
                      ('th32DefaultHeapID',c.POINTER(c.c_ulong)),('th32ModuleID',wt.DWORD),
                      ('cntThreads',wt.DWORD),('th32ParentProcessID',wt.DWORD),
                      ('pcPriClassBase',c.c_long),('dwFlags',wt.DWORD),('szExeFile',c.c_wchar*260)]
        CreateToolhelp32Snapshot=k.CreateToolhelp32Snapshot
        CreateToolhelp32Snapshot.argtypes=[wt.DWORD,wt.DWORD]; CreateToolhelp32Snapshot.restype=c.c_void_p
        Process32FirstW=k.Process32FirstW
        Process32FirstW.argtypes=[c.c_void_p,c.POINTER(PROCESSENTRY32W)]; Process32FirstW.restype=c.c_bool
        Process32NextW=k.Process32NextW
        Process32NextW.argtypes=[c.c_void_p,c.POINTER(PROCESSENTRY32W)]; Process32NextW.restype=c.c_bool
        snap=CreateToolhelp32Snapshot(0x2,0)
        if not snap:return f'pid={target}'
        try:
            entry=PROCESSENTRY32W(); entry.dwSize=c.sizeof(PROCESSENTRY32W)
            table={}
            ok=Process32FirstW(snap,c.byref(entry))
            while ok:
                table[int(entry.th32ProcessID)]=(int(entry.th32ParentProcessID),entry.szExeFile)
                ok=Process32NextW(snap,c.byref(entry))
        finally:k.CloseHandle(snap)
        parts=[]; cur=target
        for _ in range(4):
            row=table.get(cur)
            if not row:break
            ppid,name=row
            parts.append(f'{name}#{cur}')
            cur=ppid
        return ' <- '.join(parts) if parts else f'pid={target}'
    except Exception as error:
        return f'pid={target} ({error})'

def audit_mysql_stop(reason):
    """Record who asked mysqladmin shutdown so start-db failures can name the stopper."""
    (HOME/'logs').mkdir(exist_ok=True)
    line=time.strftime('%Y-%m-%dT%H:%M:%S')+f'Z stop-mysql reason={reason} chain={parent_process_summary()}\n'
    try:
        with (HOME/'logs'/'mysql-stop-audit.log').open('a',encoding='utf-8') as audit:
            audit.write(line)
    except OSError:pass
    print('MySQL shutdown audit: '+line.strip(),flush=True)

def confirm_mysql_stable(state,port=None,seconds=3):
    """After first ready, require the port to stay up briefly so a racing stop is not reported as success."""
    ini=read_mysql_ini()
    port=int(port or ini.get('port') or 33360)
    deadline=time.monotonic()+seconds
    while time.monotonic()<deadline:
        if not mysql_port_ready(port):
            dump_mysql_error_log()
            raise RuntimeError(
                f'MySQL opened port {port} then dropped it within {seconds}s.'
                +describe_mysql_shutdown_hint())
        time.sleep(.25)
    if not mysql_port_ready(port):
        dump_mysql_error_log()
        raise RuntimeError(
            f'MySQL is not listening on {port} after ready.'
            +describe_mysql_shutdown_hint())
    print(f'MySQL stayed up on 127.0.0.1:{port} after ready check',flush=True)

def wait_mysql(state,port=None,seconds=180,attempt=None,launched_pid=None):
    """Wait until MySQL accepts connections; fail fast if the launched process died.

    If our launch loses a Bind race but a healthy zone mysqld already owns the port,
    adopt that listener as success instead of reporting 'exited before opening port'.
    """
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
    def owned_listener():
        pid=listener(port)
        if not pid: return None
        current=identity(pid)
        if not current: return None
        if not same_mysqld_image(current['path'], exe):
            return None
        return pid
    def adopt_healthy(reason):
        try:
            if try_adopt_existing_mysql(state, port):
                print(f'已接管：{reason}',flush=True)
                return True
        except RuntimeError as error:
            print(f'无法接管现有端口 {port}：{error}',flush=True)
        return False
    def bind_collision_in_log():
        text=recent_mysql_error_text(attempt)
        if not text:return False
        low=text.lower()
        return (
            'do you already have another mysqld' in low
            or 'bind on tcp/ip port' in low
            or 'bind on unix socket' in low
            or ('another mysqld server running on port' in low)
        )
    end=time.monotonic()+seconds
    last_alive=True
    while time.monotonic()<end:
        listen_pid=owned_listener()
        if listen_pid is not None:
            # Prefer recording the real listener (child), not the short-lived monitor parent.
            if adopt_healthy(f'端口 {port} 已由本区 mysqld PID {listen_pid} 监听'):
                return
            print(f'MySQL is accepting connections on 127.0.0.1:{port}',flush=True)
            return
        # Bind race: our launch lost — if anyone healthy already owns the port, adopt as success.
        if bind_collision_in_log() or (launched_pid is not None and mysql_port_ready(port)):
            if adopt_healthy(
                    f'检测到端口撞车/Bind 失败文案，但端口 {port} 已有本区健康库 —— 按接管成功（退出码 0）'):
                return
            if owned_listener() is not None:
                print(f'MySQL is accepting connections on 127.0.0.1:{port}（撞车后接管）',flush=True)
                return
        if launched_pid is not None and mysql_port_ready(port) and owned_listener() is None:
            # Port up under another image — still try zone adopt (junction / ping) before failing.
            if adopt_healthy(f'端口 {port} 已有可 ping 的本区库（本次 launch PID {launched_pid} 未抢到端口）'):
                return
            if bind_collision_in_log() and _ping_ok(port):
                if adopt_healthy(f'Bind 失败但端口 {port} ping 成功 —— 接管'):
                    return
            foreign=listener(port)
            dump_mysql_error_log(attempt=attempt)
            raise RuntimeError(
                f'Port {port} is open but not owned by this release mysqld'
                +(f' (PID {foreign})' if foreign else '')+'.'
                +describe_mysql_shutdown_hint(attempt))
        if launched_pid is None and mysql_port_ready(port):
            if adopt_healthy(f'端口 {port} 已可连接') or owned_listener() is not None:
                print(f'MySQL is accepting connections on 127.0.0.1:{port}',flush=True)
                return
            print(f'MySQL is accepting connections on 127.0.0.1:{port}',flush=True)
            return
        if record:
            still=alive(record)
            # Monitor parent may stay "alive" while child aborted on Bind — treat log collision as exit.
            if (not still and last_alive) or (still and bind_collision_in_log()):
                child_deadline=time.monotonic()+15
                while time.monotonic()<child_deadline:
                    if owned_listener() is not None:
                        if adopt_healthy(f'端口 {port} 已由本区库监听'):
                            return
                        print(f'MySQL is accepting connections on 127.0.0.1:{port}',flush=True)
                        return
                    if adopt_healthy(
                            f'本次启动进程已退出/Bind 撞车，但端口 {port} 已有本区健康 mysqld（常见于并发点击/双开撞车）'):
                        return
                    time.sleep(.25)
                if adopt_healthy(
                        f'本次启动进程已退出，端口 {port} 仍由本区健康库占用 —— 按接管成功处理'):
                    return
                if bind_collision_in_log() and mysql_port_ready(port) and adopt_healthy(
                        f'error log 显示 already/Bind，端口 {port} 仍可连 —— 按接管成功'):
                    return
                dump_mysql_error_log(attempt=attempt)
                raise RuntimeError(
                    f'MySQL process exited before opening port {port}. '
                    'Inspect THIS attempt mysql-error.log above (bad datadir, incomplete vendor, VC++ runtime, permissions).'
                    +describe_mysql_shutdown_hint(attempt))
            last_alive=still
        time.sleep(.25)
    if adopt_healthy(f'等待超时但端口 {port} 已有本区健康库'):
        return
    dump_mysql_error_log(attempt=attempt)
    alive_txt='alive' if record and alive(record) else 'not alive'
    raise RuntimeError(
        f'Port {port} did not open within {seconds}s (recorded mysqld {alive_txt}). '
        'See THIS attempt mysql-error.log above.'+describe_mysql_shutdown_hint(attempt))
def receive(sock,size):
    data=b''
    while len(data)<size:
        part=sock.recv(size-len(data))
        if not part:raise EOFError('Guard connection closed')
        data+=part
    return data
def frame(sock):return receive(sock,struct.unpack('<H',receive(sock,2))[0])
def guard(command):
    if command.strip().lower()=='check':
        raise RuntimeError('Guard check launches a GS configuration-check process; use guard_snapshot for read-only health inspection')
    credentials=json.loads((HOME/'credentials.json').read_text())
    with socket.create_connection(('127.0.0.1',8810),timeout=20) as sock:
        login=struct.pack('<H32s32s',9,b'cqyh_local',credentials['guard'].encode())
        sock.sendall(struct.pack('<H',len(login))+login)
        while True:
            packet=frame(sock)
            if struct.unpack_from('<H',packet)[0]==10:
                error=struct.unpack_from('<i',packet,2)[0]
                if error!=1:raise RuntimeError(f'Guard authentication failed: {error}')
                break
        packet=struct.pack('<H',13)+command.encode()+b'\0'
        sock.sendall(struct.pack('<H',len(packet))+packet)
        try:
            while True:
                packet=frame(sock)
                if struct.unpack_from('<H',packet)[0]==14:
                    print(packet[6:].split(b'\0',1)[0].decode('gbk',errors='replace'),flush=True)
                    return
        except EOFError:
            if command!='quit':raise

def guard_snapshot():
    """Authenticate and read the initial process sync; send no operator command."""
    credentials=json.loads((HOME/'credentials.json').read_text())
    records=[]
    with socket.create_connection(('127.0.0.1',8810),timeout=10) as sock:
        login=struct.pack('<H32s32s',9,b'cqyh_local',credentials['guard'].encode())
        sock.sendall(struct.pack('<H',len(login))+login)
        authenticated=False
        while True:
            try:packet=frame(sock)
            except socket.timeout:
                if not authenticated:raise RuntimeError('Guard did not acknowledge status authentication')
                break
            message=struct.unpack_from('<H',packet)[0]
            if message==10:
                error=struct.unpack_from('<i',packet,2)[0]
                if error!=1:raise RuntimeError(f'Guard authentication failed: {error}')
                authenticated=True
                sock.settimeout(.5)
            elif message==12 and len(packet)==19:
                _,kind,pid,state,session,automatic=struct.unpack('<HBIiIi',packet)
                records.append({'type':kind,'pid':pid,'state':state,'session':session,'automatic':bool(automatic)})
    return {'authenticated':authenticated,'processes':records}

def ensure_cert_ready(state,timeout=45):
    """GS/MS certificate initializers have no retry: wait for the owned listener first."""
    record=state['processes'].get('certserver')
    if not record or not alive(record):raise RuntimeError('CertServer exited before readiness')
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        if not alive(record):raise RuntimeError('CertServer exited before listening on 8111; inspect certserver/log')
        if listener(8111)==record['pid']:
            print('Cert ready: owned PID '+str(record['pid'])+' listening on 127.0.0.1:8111',flush=True)
            return
        time.sleep(.25)
    raise RuntimeError('CertServer did not listen on 8111 within '+str(timeout)+'s; GS/MS were not launched')

def ensure_guard_ready(state,timeout=45):
    """Wait until Guard accepts control auth on 8810, not only TCP listen."""
    record=state['processes'].get('guardserver')
    if not record or not alive(record):
        raise RuntimeError('guardserver not running after launch')
    end=time.monotonic()+timeout
    last=None
    while time.monotonic()<end:
        if not alive(record):
            raise RuntimeError('guardserver exited before becoming ready on 8810')
        try:
            snap=guard_snapshot()
            if snap.get('authenticated'):
                print('Guard ready: authenticated on 127.0.0.1:8810',flush=True)
                return
        except (OSError,RuntimeError,socket.timeout) as error:
            last=error
        time.sleep(.25)
    raise RuntimeError(f'Guard did not authenticate on 8810 within {timeout}s: {last}')

def ready(state):
    required=CORE+['nameserver','certserver','guardserver','mysql']
    if not all(n in state['processes'] and alive(state['processes'][n]) for n in required):return False
    # Gate can announce readiness before GS has finished scene initialization.
    # Require the current GameServer log, rather than any core service's log.
    game_pid = state['processes']['gameserver']['pid']
    for path in (BIN/'log').rglob(f'game_server_{game_pid}_*.log'):
        if path.stat().st_mtime<state['started']:continue
        # Read this current process's startup marker from the beginning. Combat
        # logs can push it out of the former 512 KiB tail while GS stays ready.
        # Stream and return at the first match; do not load a growing log whole.
        marker=b'all servers are ready'
        carry=b''
        with path.open('rb') as file:
            while chunk:=file.read(64*1024):
                data=carry+chunk
                if marker in data:return True
                carry=data[-(len(marker)-1):]
    return False
def status(state):
    return {'ready':ready(state),'processes':{n:{'pid':r['pid'],'running':alive(r)} for n,r in state['processes'].items()}}
def terminate_owned(record):
    if not alive(record):return
    handle=k.OpenProcess(0x1001,False,record['pid'])
    if not handle:raise RuntimeError('Cannot open owned process for cleanup')
    try:
        # Verify creation time/image again before acting on the PID.
        if not alive(record):return
        k.TerminateProcess.argtypes=[c.c_void_p,c.c_uint]
        if not k.TerminateProcess(handle,0):raise c.WinError(c.get_last_error())
    finally:k.CloseHandle(handle)
def find_local_game():
    table=_process_table()
    if os.getpid() not in table:
        raise RuntimeError('无法核对本机进程，已取消补启动。')
    exe=(BIN/'gameserver/gameserver64.exe').resolve()
    matches=[]
    for pid,(_,name) in table.items():
        if name.casefold()!=exe.name.casefold():continue
        info=identity(pid)
        if not info:
            raise RuntimeError('无法确认 Game 进程身份，请用开区控制台的同一 Windows 用户运行。')
        if pathlib.Path(info['path'])==exe:
            matches.append({'pid':pid,'identity':info})
    if len(matches)>1:raise RuntimeError('本区有多个 Game 实例，请先核对。未停止任何进程。')
    return matches[0] if matches else None

def recover_game(state):
    records=state['processes']
    required=[n for n in CORE if n!='gameserver']+['mysql','guardserver','nameserver','certserver']
    missing=[n for n in required if not records.get(n) or not alive(records[n])]
    if missing:raise RuntimeError('请先核实其他服务状态：'+', '.join(missing)+'。未补启动。')
    if listener(8810)!=records['guardserver']['pid']:
        raise RuntimeError('本区 Guard 未就绪，取消补启动。')
    game=find_local_game()
    if not game:
        if records.get('gameserver') and alive(records['gameserver']):
            raise RuntimeError('进程快照不一致，请稍后重试。')
        save(state) # preflight write/rename before starting Game
        game=find_local_game()
    if game:
        records['gameserver']=game
        save(state)
        print('已登记现有 Game，未重复启动。',flush=True)
    else:
        print('未发现本区 Game，仅补启动一次。',flush=True)
        launch(state,'gameserver',BIN/'gameserver/gameserver64.exe')
        game=records['gameserver']
    pid=game['pid']
    print(f'Game PID {pid}，正在核对本次启动日志，请勿重复启动。',flush=True)
    end=time.monotonic()+180
    while time.monotonic()<end:
        if not alive(game):
            raise RuntimeError(f'Game 已退出。请检查 bin/log 下 game_server_{pid}_*.log 的最后 30 行。')
        if ready(state):
            print('READY - Game 日志已确认 all servers are ready。请刷新控制台。',flush=True)
            return
        time.sleep(2)
    raise RuntimeError(f'Game 仍在运行，尚未确认 READY。请勿重复启动，请查看 game_server_{pid}_*.log。')

def main():
    state=load(); action=sys.argv[1]
    if action in ('start-db','start','stop'):recover_pending(state)
    if action=='recover-game':return recover_game(state)
    if action=='start-db':
        force='--force' in sys.argv[2:]
        port=int(read_mysql_ini().get('port') or 33360)
        if force:
            # Force must run BEFORE adopt/launch: free parent+child, wait until port idle, then start fresh.
            print(f'start-db --force：先释放端口 {port}，不接管现有实例。',flush=True)
            force_free_mysql_port(port)
            if find_port_owner(port) is not None or tcp_open(port):
                raise RuntimeError(f'--force 后端口 {port} 仍未空闲，拒绝启动第二个 mysqld。')
            print(f'端口 {port} 已确认空闲，继续 start-db。',flush=True)
        else:
            # Normal path: healthy listener => adopt; never double-launch.
            if try_adopt_existing_mysql(state):
                confirm_mysql_stable(state,seconds=1)
                return
        ensure_mysql_ini_paths()
        mysql_exe=HOME/'vendor'/'mysql-26.10.0-winx64'/'bin'/'mysqld.exe'
        if not mysql_exe.is_file():
            dump_mysql_error_log()
            raise RuntimeError('mysqld.exe missing: '+str(mysql_exe)+'; use the full WS release vendor MySQL')
        # After ini fix (non-force) another healthy instance may already own the port.
        if not force and try_adopt_existing_mysql(state):
            confirm_mysql_stable(state,seconds=1)
            return
        if force and (find_port_owner(port) is not None or tcp_open(port)):
            raise RuntimeError(f'准备 launch 前端口 {port} 再次被占用，已中止（避免双开）。')
        attempt=begin_mysql_start_attempt()
        ini=read_mysql_ini()
        basedir=pathlib.Path(ini.get('basedir') or '')
        datadir=pathlib.Path(ini.get('datadir') or '')
        if not basedir.is_dir():
            dump_mysql_error_log(attempt=attempt)
            raise RuntimeError('my.ini basedir does not exist: '+str(basedir)+'; rewrite my.ini to this runtime before start-db')
        if not datadir.is_dir():
            dump_mysql_error_log(attempt=attempt)
            raise RuntimeError('my.ini datadir does not exist: '+str(datadir)+'; prepare data/mysql or rewrite my.ini')
        if not (basedir/'share').is_dir():
            dump_mysql_error_log(attempt=attempt)
            raise RuntimeError('MySQL basedir is incomplete (missing share): '+str(basedir/'share'))
        log_path=pathlib.Path(attempt['path'])
        # Pass defaults-file with forward slashes; keep argv free of accidental escape interpretation.
        mysql_args=['--defaults-file='+ini_path_text(HOME/'my.ini'),'--log-error='+ini_path_text(log_path)]+(['--console'] if foreground('mysql') else [])
        before_pid=listener(int(ini.get('port') or 33360))
        # One more adopt gate: ensure_mysql_ini_paths / begin_attempt can take seconds.
        if not force and try_adopt_existing_mysql(state):
            confirm_mysql_stable(state,seconds=1)
            return
        launch(state,'mysql',mysql_exe,mysql_args,HOME)
        record=state['processes'].get('mysql')
        if not record or record.get('identity') is None:
            # Launch returned without a process — either adopt inside launch, or instant death.
            if try_adopt_existing_mysql(state):
                confirm_mysql_stable(state,seconds=1)
                return
            dump_mysql_error_log(attempt=attempt)
            raise RuntimeError('MySQL failed to stay up right after launch; inspect THIS attempt mysql-error.log')
        # If launch() adopted instead of spawning, record pid may be the listener — still OK.
        attempt['pid']=record.get('pid')
        launched=None if (before_pid and record.get('pid')==before_pid) else record.get('pid')
        try:
            wait_mysql(state, attempt=attempt, launched_pid=launched)
        except RuntimeError as error:
            err=str(error)
            if try_adopt_existing_mysql(state):
                print(f'wait_mysql 报错但端口 {port} 已可接管，按成功处理：{error}',flush=True)
            else:
                dump_mysql_error_log(attempt=attempt)
                raise
        adopt_mysql_listener(state)
        # If our launched monitor died after child Bind-fail but port is healthy, adopt already done.
        if not mysql_port_ready(port):
            if try_adopt_existing_mysql(state):
                pass
            else:
                dump_mysql_error_log(attempt=attempt)
                raise RuntimeError(f'wait_mysql 结束后端口 {port} 仍未监听')
        confirm_mysql_stable(state)
    elif action=='start':
        if not (HOME/'database-imported.flag').exists():raise RuntimeError('Database setup has not completed')
        mode='foreground' if foreground() else 'background'
        settings=display_settings()
        changed=state.get('display_mode') not in (None,mode) or (state.get('display_settings') is not None and state['display_settings']!=settings)
        if changed and any(alive(r) for r in state['processes'].values()):
            raise RuntimeError('Display mode changed. Run the stop launcher before starting again.')
        state['display_mode']=mode
        state['display_settings']=settings
        save(state)
        print('Console display mode: '+mode+' ('+str(DISPLAY_CONFIG)+')',flush=True)
        if not any(alive(r) for n,r in state['processes'].items() if n in CORE):state['started']=time.time()
        ensure_mysql_ini_paths()
        mysql_exe=HOME/'vendor'/'mysql-26.10.0-winx64'/'bin'/'mysqld.exe'
        if not mysql_exe.is_file():
            dump_mysql_error_log()
            raise RuntimeError('mysqld.exe missing: '+str(mysql_exe)+'; use the full WS release vendor MySQL')
        if try_adopt_existing_mysql(state):
            confirm_mysql_stable(state,seconds=1)
        else:
            attempt=begin_mysql_start_attempt()
            log_path=pathlib.Path(attempt['path'])
            mysql_args=['--defaults-file='+ini_path_text(HOME/'my.ini'),'--log-error='+ini_path_text(log_path)]+(['--console'] if foreground('mysql') else [])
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
        ensure_runtime_bin_log()
        launch(state,'certserver',BIN/'certserver/certserver64_d.exe',['/console-visible' if foreground('certserver') else '/console'],cwd=BIN/'certserver')
        ensure_cert_ready(state)
        launch(state,'nameserver',BIN/'nameserver/nameserver64.exe')
        launch(state,'guardserver',BIN/'_GUARD/guardserver64_d.exe',['/foreground' if foreground('guardserver') else '/headless'],BIN/'_GUARD')
        ensure_guard_ready(state)
        for name in CORE:
            arguments=[('--foreground' if foreground(name) else '--background')] if name in ('loginserver','balanceserver') else []
            launch(state,name,BIN/name/(name+'64.exe'),arguments)
        print('Services launched. Use status to check readiness; the first game-world load can take several minutes.')
    elif action=='status':print(json.dumps(status(state),indent=2))
    elif action=='guard-status':print(json.dumps(guard_snapshot(),indent=2))
    elif action=='stop':
        guard_record=state['processes'].get('guardserver')
        if guard_record and alive(guard_record):
            guard('stop')
        elif any(alive(r) for n,r in state['processes'].items() if n in CORE):
            raise RuntimeError('Core services are running without guard; refusing to terminate game processes')
        end=time.monotonic()+120
        while time.monotonic()<end and any(alive(r) for n,r in state['processes'].items() if n in CORE):time.sleep(.5)
        running=[n for n,r in state['processes'].items() if n in CORE and alive(r)]
        if running:raise RuntimeError('Graceful shutdown unfinished; database kept running: '+', '.join(running))
        if guard_record and alive(guard_record):guard('quit')
        for name in ['nameserver','certserver']:
            if record:=state['processes'].get(name):
                if alive(record):
                    subprocess.run([sys.executable,str(HOME/'console_signal.py'),name],check=True)
                    end=time.monotonic()+30
                    while alive(record) and time.monotonic()<end:time.sleep(.25)
                    if alive(record):raise RuntimeError(name+' did not finish normal shutdown; database kept running')
        mysql_record=state['processes'].get('mysql')
        if mysql_record and alive(mysql_record):
            stop_port=int(read_mysql_ini().get('port') or 33360)
            audit_mysql_stop(f'control.py stop -> mysqladmin shutdown (port {stop_port})')
            result=subprocess.run([str(HOME/'vendor/mysql-26.10.0-winx64/bin/mysqladmin.exe'),'--defaults-file='+str(HOME/'mysql-admin.cnf'),'--host=127.0.0.1','--port='+str(stop_port),'--user=root','shutdown'],capture_output=True)
            if result.returncode:raise RuntimeError(result.stderr.decode(errors='replace'))
            end=time.monotonic()+60
            while alive(mysql_record) and time.monotonic()<end:time.sleep(.25)
            if alive(mysql_record):raise RuntimeError('MySQL is still shutting down; do not start another instance')
        print('Game services stopped through guard; isolated MySQL shut down.')
    elif action=='cleanup-failed-start':
        if ready(state):raise RuntimeError('Refusing forced cleanup of a ready server; use stop')
        for name in reversed(CORE):
            if record:=state['processes'].get(name):terminate_owned(record)
        if record:=state['processes'].get('guardserver'):terminate_owned(record)
        if record:=state['processes'].get('certserver'):terminate_owned(record)
        print('Cleaned up only owned processes from a failed local startup; database retained.')
    else:raise RuntimeError('Unknown command')
if __name__=='__main__':
    try:
        # Serialize mutating commands from repeated/double-clicked launchers.
        if len(sys.argv)>1 and sys.argv[1]!='status':
            with (HOME/'control.lock').open('a+b') as lock:
                lock.seek(0)
                if not lock.read(1):lock.write(b'0');lock.flush()
                lock.seek(0)
                try:msvcrt.locking(lock.fileno(),msvcrt.LK_NBLCK,1)
                except OSError:raise RuntimeError('Another start/stop command is running; wait for it to finish')
                try:main()
                finally:lock.seek(0);msvcrt.locking(lock.fileno(),msvcrt.LK_UNLCK,1)
        else:main()
    except Exception as error:
        print(str(error),file=sys.stderr);sys.exit(1)
