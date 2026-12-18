"""Production CL flags with /Zs /Y-; all private outputs, no MSBuild/shared PCH writes."""
from pathlib import Path
import re,sys,subprocess,json
repo=Path(__file__).resolve().parents[3];out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
spec={'manageserver':['commerce/ws_gmm.cpp','auction/auction_mgr.cpp','message_handler_client.cpp','message_handler_gs.cpp','message_handler.cpp','real_money_shop/real_money_shop.cpp'],'gameworld':['item/item_bag.cpp','item/stall.cpp','message/item_handler.cpp'],'gameserver':['gs_message_handler.cpp']}
vc=Path(r'C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat');results=[]
for target,files in spec.items():
 build=repo/f'Server/build/vs2022/NewServer/src/{target}';log=build/f'{target}.dir/Debug/{target}.tlog/CL.command.1.tlog';lines=log.read_text(encoding='utf-16').splitlines();args=next(lines[i+1] for i in range(0,len(lines)-1,2) if 'CMAKE_PCH.CXX' not in lines[i] and lines[i].startswith('^'))
 args=args.rsplit(' ',1)[0]
 for pattern in [r'/Y[uc](?:"[^"]*"|\S+)',r'/F[pod](?:"[^"]*"|\S+)',r'/Z[i7]\b',r'/FS\b',r'/MP\d*\b']:args=re.sub(pattern,'',args,flags=re.I)
 for rel in files:
  source=repo/f'Server/NewServer/src/{target}'/rel;label=target+'-'+source.stem;rsp=out/(label+'.rsp');rsp.write_text(args+' /Zs /Y- "'+str(source)+'"',encoding='utf-16');cmd=out/(label+'.cmd');cmd.write_text('@echo off\ncall "'+str(vc)+'" -vcvars_ver=14.43 >nul\ncl @"'+str(rsp)+'"\nexit /b %errorlevel%\n',encoding='ascii');p=subprocess.run(['cmd.exe','/c',str(cmd)],cwd=build,capture_output=True);(out/(label+'.log')).write_bytes(p.stdout+p.stderr);results.append({'target':target,'source':str(source),'syntax_only':True,'exit':p.returncode});print(label,p.returncode,flush=True)
(out/'results.json').write_text(json.dumps(results,indent=2));sys.exit(1 if any(r['exit'] for r in results) else 0)
