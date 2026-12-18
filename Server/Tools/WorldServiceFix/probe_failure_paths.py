"""Real negative paths: no silent teleport failure, no statue retry lock."""
import json,secrets,struct,sys,traceback
from pathlib import Path
from probe_services import Client,gm,visit,dialog,select,balances
def main():
    result={'success':False,'gui_verified':False,'owned_disposable_role_only':True};c=None
    original=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Client('nf',class_id=6);result['role']=c.role;gm(c,'level 60')
        visit(c,6114,147);wallet=balances(c).get(1,0)
        if wallet:gm(c,f'addmoney 1 {-wallet}')
        mark=len(c.received);select(c,1);c.drain(1)
        result['unaffordable_teleport_dialog']=dialog(c)
        assert c.scene==147 and not any(k==41 for k,p in c.received[mark:])
        assert '传送失败' in ''.join(dialog(c)) and balances(c).get(1,0)==0
        result['statue_rejections']=[]
        for _ in range(2):
            visit(c,8611,143);mark=len(c.errors);select(c,1)
            errors=c.errors[mark:];assert all(e=='Game returned error 8967' for e in errors),errors
            assert '未能树立雕像' in ''.join(dialog(c))
            result['statue_rejections'].append(errors)
        assert result['statue_rejections'][0]==result['statue_rejections'][1]
        result['statue_rejection_boundary']='Bare fixture may fail the power check before native guild eligibility; this proves repeatable failure dialogue, not successful erection.'
        visit(c,6126,147);result['forge_dialog']=dialog(c)
        assert '<#UI:EquipRemake>' in ''.join(dialog(c))
        result['success']=True
    except Exception as exc:result.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        if c:c.close()
        secrets.token_hex=original;Path(sys.argv[1]).write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(result,ensure_ascii=True));return 0 if result['success'] else 1
if __name__=='__main__':sys.exit(main())
