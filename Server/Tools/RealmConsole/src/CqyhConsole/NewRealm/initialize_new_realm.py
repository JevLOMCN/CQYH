"""First-run setup, ONLY for the empty database included with this distribution."""
from pathlib import Path
import configparser, datetime, ipaddress, json, os, secrets, socket, subprocess, sys, time

ROOT=Path(__file__).resolve().parent
RT=ROOT/'runtime'
DATA=ROOT/'data/mysql'
VENDOR=RT/'vendor/mysql-26.10.0-winx64'
def write(p,s):
    p.parent.mkdir(parents=True,exist_ok=True);p.write_text(s,encoding='utf-8')
def dump(p,v):write(p,json.dumps(v,ensure_ascii=False,indent=2))
def port_used(port):
    with socket.socket() as sock:
        return sock.connect_ex(('127.0.0.1',port))==0
def run(args,**kw):
    r=subprocess.run([str(x) for x in args],stdout=subprocess.PIPE,stderr=subprocess.PIPE,**kw)
    if r.returncode:raise RuntimeError(r.stderr.decode(errors='replace')[-2000:])
    return r
def main():
    if (RT/'database-imported.flag').exists() or (DATA.exists() and any(DATA.iterdir())):
        raise RuntimeError('Existing database detected. Refusing initialization; NEVER delete an existing realm database.')
    if any(port_used(p) for p in (33360,8011,8012,18701,8810)):
        raise RuntimeError('Server ports are already occupied. Use an idle NEW server; no existing process will be stopped.')
    public=input('New server public IPv4: ').strip()
    ipaddress.IPv4Address(public)
    opening=input('Opening date YYYY-MM-DD (empty=today): ').strip() or str(datetime.date.today())
    datetime.date.fromisoformat(opening)
    dbpass=secrets.token_hex(20);rootpass=secrets.token_hex(24);backend=secrets.token_hex(24);guard=secrets.token_hex(14)
    DATA.mkdir(parents=True,exist_ok=True)
    write(RT/'my.ini',f'[mysqld]\nmysqlx=OFF\nbind-address=127.0.0.1\nport=33360\nbasedir={VENDOR.as_posix()}\ndatadir={DATA.as_posix()}\nlog-error={(RT/"logs/mysql-error.log").as_posix()}\npid-file={(RT/"mysql.pid").as_posix()}\n')
    write(RT/'mysql-admin.cnf',f'[client]\nuser=root\npassword={rootpass}\nhost=127.0.0.1\nport=33360\n')
    dump(RT/'credentials.json',{'guard':guard})
    dbfields='szDBIPAddress="127.0.0.1",dwDBPort=33360,szDBAccount="cqyh_local",szDBPassword="'+dbpass+'",szDBName="cqyh_name",'
    for prefix in ('Log','Slaver','SlaverLog'):
        dbfields+=f'sz{prefix}DBIPAddress="127.0.0.1",dw{prefix}DBPort=33360,sz{prefix}DBAccount="cqyh_local",sz{prefix}DBPassword="{dbpass}",sz{prefix}DBName="cqyh_name",'
    write(RT/'bin/globalconfig/area_config.local.lua','AreaConfig={ DB={'+dbfields+'}, NS={szDBIPAddress="127.0.0.1",dwDBPort=33360,szDBAccount="cqyh_local",szDBPassword="'+dbpass+'",szDBName="cqyh_names"}, Common={szGuardAddress="127.0.0.1",szReportAbsolutePath="..\\\\..\\\\reports\\\\"} };\n')
    # Resolve sanitized dormant credential fields without inheriting old passwords.
    for p in (RT/'bin').rglob('*'):
        if p.is_file() and p.suffix.lower() in {'.lua','.ini'}:
            raw=p.read_bytes()
            if b'__NEW_SECRET__' in raw:p.write_bytes(raw.replace(b'__NEW_SECRET__',secrets.token_hex(24).encode()))
    guardfile=RT/'bin/_GUARD/guardconfig/guard_area.local.lua'
    import re
    raw=guardfile.read_bytes();raw=re.sub(rb'(szMTPwd\s*=\s*)"[^"]*"',lambda m:m[1]+b'"'+guard.encode()+b'"',raw);guardfile.write_bytes(raw)
    ini=RT/'bin/ws-compat.ini'
    cfg=configparser.ConfigParser();cfg.optionxform=str;cfg.read(ini,encoding='utf-8-sig')
    cfg['WS'].update({'ListenAddress':'0.0.0.0','BackendKey':backend,'OpeningDate':opening})
    with ini.open('w',encoding='utf-8') as f:cfg.write(f)
    write(RT/'bin/loginserver/auth-ticket.ini',f'[Auth]\nHost=127.0.0.1\nPort=8012\n\n[Group1]\nKey={backend}\n')
    # NameServer is a standalone executable reading INI, not the game's Lua NS block.
    for ini_path in (RT/'bin/nameserver.ini', RT/'bin/nameserver/nameserver.ini'):
        names_cfg=configparser.ConfigParser();names_cfg.optionxform=str
        if ini_path.exists():names_cfg.read(ini_path,encoding='utf-8-sig')
        if not names_cfg.has_section('net'):names_cfg.add_section('net')
        names_cfg['net'].update({'ip':'127.0.0.1','port':'8909'})
        if not names_cfg.has_section('db'):names_cfg.add_section('db')
        names_cfg['db'].update({'ip':'127.0.0.1','port':'33360','account':'cqyh_local','password':dbpass,'db_name':'cqyh_names','charset':'utf8mb4'})
        with ini_path.open('w',encoding='utf-8') as f:names_cfg.write(f)
    groupfile=RT/'bin/globalconfig/group_config.lua'
    raw=groupfile.read_bytes()
    raw=re.sub(rb'(szStartDate\s*=\s*)"\d{4}-\d{2}-\d{2}"',lambda m:m[1]+b'"'+opening.encode()+b'"',raw)
    groupfile.write_bytes(raw)
    app=json.loads((RT/'private/appsettings.template.json').read_text(encoding='utf-8'))
    for srv in app['Servers']:
        srv['ConnectionString']=srv['ConnectionString'].replace('__DB_PASSWORD__',dbpass)
        srv['BackendKey']=backend;srv['GameAuthConfigPath']=(RT/'bin/loginserver/auth-ticket.ini').as_posix();srv['Endpoint']=public+':18701'
    dump(RT/'private/appsettings.json',app)
    layout=json.loads((RT/'runtime-layout.json').read_text())
    layout.update(account_exe=(RT/'account/WsAccountServer.exe').as_posix(),account_config=(RT/'private/appsettings.json').as_posix(),ws_endpoint=public+':18701',ws_listen_address='0.0.0.0')
    dump(RT/'runtime-layout.json',layout)
    dump(ROOT/'开区管理控制台/console.json',{'runtimeRoot':RT.as_posix(),'releaseRoot':ROOT.as_posix(),'python':sys.executable,'protectedRuntimeRoots':[RT.as_posix()]})
    write(RT/'.cqyh-python',sys.executable)
    zone_id=layout['realm_id']
    zone_name=next(srv['Name'] for srv in app['Servers'] if srv['Id']==zone_id)
    if any(ch in zone_name+zone_id for ch in '|\r\n\0'):raise ValueError('Invalid realm name or ID')
    write(ROOT/'http/list.txt',f'AccountSrvHost={public}:8011\n\n[服务器列表]\n电信|{zone_id}|{zone_name}|{public}:18701|65280|0|\n')
    # --initialize-insecure applies only to this newly created empty datadir.
    print('Initializing a NEW empty database (no game services are being launched)...',flush=True)
    run([VENDOR/'bin/mysqld.exe','--defaults-file='+str(RT/'my.ini'),'--initialize-insecure'],creationflags=subprocess.CREATE_NO_WINDOW)
    proc=subprocess.Popen([str(VENDOR/'bin/mysqld.exe'),'--defaults-file='+str(RT/'my.ini')],creationflags=subprocess.CREATE_NO_WINDOW)
    authenticated=False
    try:
        for _ in range(90):
            if port_used(33360):break
            if proc.poll() is not None:raise RuntimeError('New MySQL exited. Inspect runtime/logs/mysql-error.log')
            time.sleep(1)
        else:raise RuntimeError('New MySQL startup timed out')
        client=VENDOR/'bin/mysql.exe'
        sql=f"ALTER USER 'root'@'localhost' IDENTIFIED BY '{rootpass}';\n".encode()
        run([client,'--no-defaults','--host=127.0.0.1','--port=33360','--user=root'],input=sql);authenticated=True
        sql=(ROOT/'database/empty-schema.sql').read_bytes()
        sql+=f"\nCREATE USER 'cqyh_local'@'127.0.0.1' IDENTIFIED BY '{dbpass}';\nGRANT ALL PRIVILEGES ON cqyh_name.* TO 'cqyh_local'@'127.0.0.1';\nGRANT ALL PRIVILEGES ON cqyh_names.* TO 'cqyh_local'@'127.0.0.1';\n".encode()
        run([client,'--defaults-file='+str(RT/'mysql-admin.cnf')],input=sql)
        write(RT/'database-imported.flag','Fresh realm schema version 8; no player data imported.\n')
    finally:
        args=[VENDOR/'bin/mysqladmin.exe']
        args+=['--defaults-file='+str(RT/'mysql-admin.cnf')] if authenticated else ['--no-defaults','--host=127.0.0.1','--port=33360','--user=root']
        run(args+['shutdown'])
    print('Initialization complete; MySQL stopped. Open 开区管理控制台/开区管理控制台.exe to start the realm.')
    print('Credentials are local to runtime/mysql-admin.cnf and runtime/private; keep these private.')

if __name__=='__main__':
    try:main()
    except Exception as e:print('STOP: '+str(e));sys.exit(1)
