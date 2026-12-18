"""Disposable-role corpse/save/reentry/revive regression over the actual WS link."""
from pathlib import Path
import ast,json,secrets,struct,sys
sys.path.insert(0,r'D:\1.05\server-runtime-ws')
from probe_ws_functional_chain import Client
from probe_ws_basics import gm
_helper=ast.parse(Path(r'D:\1.05\compat-audit-20261127\probe_ws_sorcerer_stone.py').read_text(encoding='utf-8'))
exec(compile(ast.Module(body=[n for n in _helper.body if isinstance(n,ast.FunctionDef)
    and n.name in ('u16','u32','records','inventory')],type_ignores=[]),'<inventory decoding>','exec'))

def main():
    output=Path(sys.argv[1]);result={'success':False,'gui_observed':False,'death_fixture':'GM sethp 0; native death processing'}
    original=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    c=None
    try:
        c=Client('de',class_id=6);result['role']=c.role
        gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp')
        c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,20);assert c.wait(1004);c.enter()
        mark=len(c.received);gm(c,'sethp 0');c.drain(2)
        deaths=[p for k,p in c.received[mark:] if k==55 and struct.unpack_from('<I',p,2)[0]==c.role]
        panels=[p for k,p in c.received[mark:] if k==57]
        assert deaths,'Native corpse notification missing'
        assert panels and len(panels[-1])==55,'WS death panel data missing'
        result['death_panel']=panels[-1].hex()
        c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,20);assert c.wait(1004)
        mark=len(c.received);c.enter()
        panels=[p for k,p in c.received[mark:] if k==57]
        assert panels and len(panels[-1])==55,'Saved corpse did not regain revival panel'
        result['reentry_panel']=panels[-1].hex()
        # Populate only the exact native fee advertised for the WS immediate option.
        fee,amount=struct.unpack_from('<ii',panels[-1],47)
        if amount>0:
            if 0<fee<10:gm(c,f'addmoney {fee} {amount}')
            elif fee>0:gm(c,f'additem {fee} {amount}')
        mark=len(c.received);c.game.send(struct.pack('<HB',24,4));c.drain(3)
        revived=[p for k,p in c.received[mark:] if k==56 and struct.unpack_from('<I',p,2)[0]==c.role]
        assert revived,'Immediate resurrection did not complete through native TryRevive'
        result['revive']=revived[-1].hex()
        gm(c,'forgetspell 3213');gm(c,'learnspell 3213 0');gm(c,'fullmp')
        mark=len(c.received);c.game.send(struct.pack('<HH',33,3213));c.drain(1)
        assert any(k==94 and struct.unpack_from('<I',p,2)[0]==c.role and struct.unpack_from('<H',p,6)[0]==3213
            for k,p in c.received[mark:]),'Revived role cannot cast'
        c.drain(1)
        before=c.position;c.game.send(struct.pack('<HHH',17,before[1]+8,before[0]));c.drain(2)
        assert c.position!=before,'Revived role cannot move'
        result['movement']={'from':before,'to':c.position}
        gm(c,'additem 80201 1')
        stone=next(r for r in inventory(c.received) if r['template']==80201)
        mark=len(c.received);c.game.send(struct.pack('<HBB',45,stone['container'],stone['slot']));c.drain(3)
        assert any(k==41 for k,p in c.received[mark:]) or c.wait(41),'Return stone did not start a normal map transfer'
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39)
        assert c.scene==143,'Return stone reached wrong map'
        result['return_stone_map']=c.scene
        # Native ErrorCodeNotify also transports positive UI notifications.
        # 9473 is errPetChangeStateSuccess, emitted when death recalls a pet.
        result['success_notifications']=[e for e in c.errors if e=='Game returned error 9473']
        result['errors']=[e for e in c.errors if e!='Game returned error 9473']
        assert not result['errors']
        result['success']=True
    except BaseException as error:
        result['error']=str(error);raise
    finally:
        if c:c.close()
        secrets.token_hex=original
        output.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
        print(json.dumps(result,ensure_ascii=False))
if __name__=='__main__':main()
