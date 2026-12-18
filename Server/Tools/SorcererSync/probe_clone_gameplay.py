"""Native WS clone smoke test with disposable accounts and normal spell casts."""
from pathlib import Path
import argparse, json, secrets, struct, sys, time

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--runtime',type=Path,default=Path(r'D:\1.05\server-runtime-ws'))
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--rune',type=int,choices=(0,1,2),default=0)
    parser.add_argument('--skill-level',type=int,choices=range(4),default=0)
    parser.add_argument('--reload',action='store_true')
    args=parser.parse_args();sys.path.insert(0,str(args.runtime))
    from probe_ws_functional_chain import Client
    from probe_ws_basics import gm
    original=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    class Tracked(Client):
        def __init__(self):
            self.clones={};self.deaths={};self.gone={};self.appearances={}
            super().__init__('ph')
        def track(self,kind,p):
            super().track(kind,p)
            if kind==60:
                oid=struct.unpack_from('<I',p,3)[0]
                if oid>>28==2:
                    self.clones.setdefault(oid,time.monotonic())
                    self.game.send(struct.pack('<HII',19,oid,0))
            elif kind==64:
                self.appearances[struct.unpack_from('<I',p,2)[0]]=p.hex()
            elif kind==55:self.deaths[struct.unpack_from('<I',p,2)[0]]=time.monotonic()
            elif kind==62:self.gone[struct.unpack_from('<I',p,2)[0]]=time.monotonic()
            elif kind==63:
                for at in range(4,len(p),4):self.gone[struct.unpack_from('<I',p,at)[0]]=time.monotonic()
    c=None;result={'success':False,'gui_observed':False}
    try:
        c=Tracked();result['role']=c.role
        if args.reload:gm(c,'reload all');c.drain(5)
        for cmd in ('level 60','fullhp','fullmp'):gm(c,cmd)
        c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,20);assert c.wait(1004);c.enter()
        mark=len(c.received);gm(c,'jump sncs1')
        assert any(k==41 for k,p in c.received[mark:]) or c.wait(41)
        c.game.send(struct.pack('<HH',642,0));assert c.wait(39);assert c.scene==174;c.drain(1)
        for cmd in ('forgetspell 3212',f'learnspell 3212 {args.skill_level}',f'equiprune 3212 {args.rune}','fullmp'):gm(c,cmd)
        c.game.send(struct.pack('<HBH',39,8,3212));c.drain(.5)
        assert any(k==100 and p[2]==8 and struct.unpack_from('<H',p,3)[0]==3212 for k,p in c.received)
        c.game.send(struct.pack('<HHBBIHHH',34,3212,1,1,0,*c.position,0));c.drain(1)
        assert len(c.clones)==1,'No unique human clone appeared'
        oid,spawned=next(iter(c.clones.items()));result['clone']=oid
        assert oid in c.appearances,'No human appearance query response'
        appearance=bytes.fromhex(c.appearances[oid]);assert appearance[7]==6
        expected=(60 if args.rune==1 else 30)+10*args.skill_level
        c.drain(expected+1)
        assert oid in c.deaths and oid in c.gone,'Clone did not die and disappear naturally'
        elapsed=c.deaths[oid]-spawned;assert expected-.5<=elapsed<=expected+1,'Wrong native configured lifetime'
        result.update(rune=args.rune,skill_level=args.skill_level,expected_seconds=expected)
        result.update(lifetime_seconds=elapsed,appearance=c.appearances[oid],errors=c.errors,success=not c.errors)
        assert not c.errors
    except BaseException as error:
        result['error']=str(error);raise
    finally:
        if c:c.close()
        secrets.token_hex=original
        args.output.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
        print(json.dumps(result,ensure_ascii=False))
if __name__=='__main__':main()
