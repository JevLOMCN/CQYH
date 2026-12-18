from pathlib import Path
import json,hashlib
r=Path(__file__).parent;c=r/'candidate';d=json.loads((r/'ABC_METHODS.json').read_text(encoding='utf-8'));method=next(x for x in d['methods'] if x['method']==1126 and x['name']=='setData');code=bytes.fromhex(method['code']);old=bytes.fromhex('d166920d');new=bytes.fromhex('2c010202')
assert d['strings'][1]=='' and d['multinames'][1682]=='remainingDays'
prefix=bytes.fromhex('d066cc08240066930d');suffix=bytes.fromhex('a0d066cc08240166930da0');needle=prefix+old+suffix;assert code.count(needle)==1
relative=code.index(needle)+len(prefix);at=method['gfx_code_offset']+relative;stock=(c/'MonthlyCard.gfx').read_bytes();assert stock[at:at+4]==old;changed=stock[:at]+new+stock[at+4:];assert len(stock)==len(changed)
(c/'MonthlyCard.gfx.candidate').write_bytes(changed)
plain=(c/'UI_MonthlyCard.upk.stock').read_bytes();assert plain.count(stock)==1;raw_at=plain.index(stock);assert int.from_bytes(plain[raw_at-4:raw_at],'little')==len(stock);newplain=plain[:raw_at]+changed+plain[raw_at+len(stock):];assert len(plain)==len(newplain);(c/'UI_MonthlyCard.upk').write_bytes(newplain)
sha=lambda b:hashlib.sha256(b).hexdigest().upper()
plan=json.loads((r/'PLAIN_PATCH_PLAN.json').read_text(encoding='utf-8'));plan.append({'archive':'MMOGame/CookedPC/00042.pak','member':'MMOContent\\08.UI\\UI_MonthlyCard.upk','candidate_file':'UI_MonthlyCard.upk','stock_plain_sha256':sha(plain),'candidate_plain_sha256':sha(newplain),'changed_bytes':4,'upk_absolute_offset':raw_at+at});(r/'PLAIN_PATCH_PLAN.json').write_text(json.dumps(plan,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
report={'method_id':1126,'method':'MonthlyCard_CardItemRender.setData','gfx_offset':at,'method_code_offset':relative,'stock_hex':old.hex(),'candidate_hex':new.hex(),'stock_instruction':'getlocal1; getproperty remainingDays','candidate_instruction':'pushstring pool[1] (empty); nop; nop','same_stack_effect':1,'code_length_unchanged':True,'changed_bytes':sum(a!=b for a,b in zip(stock,changed)),'placeholder':'%s','rendered_active_label':'\u9650\u65f6\u7279\u6743','native_date_and_other_methods_unchanged':True}
(r/'GFX_PATCH_PLAN.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8');print(json.dumps(report,ensure_ascii=True))
