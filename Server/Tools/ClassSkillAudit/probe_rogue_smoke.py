"""Real smoke entity lifetime, self status and hostile movement rollback."""
from pathlib import Path
import json,secrets,struct,sys,traceback
from probe_skills import Tracked,gm,inventory
from probe_archer_mines import jump,missiles
from probe_archer_reactive import auras,hits
from probe_rogue_core import point_cast,removed,attributes

def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]);c=v=None;r={'success':False,'rune':rune,'owned_roles_only':True,'gui_verified':False}
    original=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    try:
        c=Tracked(2);v=Tracked(0);r.update(rogue=c.role,victim=v.role)
        for who,level in ((c,60),(v,59)):
            gm(who,f'level {level}');gm(who,'fullhp');gm(who,'fullmp');gm(who,'pk 3')
        weapon=next(i for i in inventory(c.received) if i['template']==89900002)
        c.game.send(struct.pack('<HBBBB',44,weapon['container'],weapon['slot'],0,0));assert c.wait(129)
        gm(c,f'equiprune 1542 {rune}');jump(c,29328,16688);jump(v,29392,16688);c.drain(9);v.drain(.1)
        assert not {o for who in (c,v) for o in who.actors if o>>28==0}-{c.role,v.role},'Foreign role'
        baseline=attributes(v.received);at=len(c.received);vt=len(v.received)
        point_cast(c,1542,*c.position);c.drain(3);v.drain(.1)
        clouds=[m for m in missiles(c.received[at:],c.role) if m['template']==15420+rune]
        r['clouds']=clouds;assert len(clouds)==1,'Missing exact smoke missile'
        assert clouds[0]['lifetime_frames']==160,'Unexpected smoke lifetime'
        r['self_states']=auras(c.received[at:],c.role)
        assert any(a['aura']==15420 for a in r['self_states']),'Owner receives no smoke benefit'
        hostile=auras(c.received[at:],v.role);r['hostile_states']=hostile
        assert not any(a['aura'] in (15420,15422) for a in hostile),'Smoke buffed hostile player'
        if rune==3:
            assert any(a['aura']==15426 for a in hostile),'No hostile slow'
            changed=attributes(v.received[vt:]);r['slowed_attributes']=changed
            assert all(changed[x]>baseline[x] for x in (18,19)),'Slow does not change actual movement attributes'
        if rune==4:
            r['all_hits']=hits(c.received[at:])
            r['combat_packets']=[{'id':k,'hex':p.hex()} for k,p in c.received[at:] if k in (93,94,95,96,97)]
            r['burst_hits']=[h for h in hits(c.received[at:]) if h['caster']==c.role and h['spell']==1542 and h['target']==v.role and h['delta']<0]
            assert len(r['burst_hits'])==1,'Burst missing or repeated'
        c.drain(11);v.drain(.1)
        if rune==3:
            restored=attributes(v.received);r['restored_attributes']=restored
            assert all(restored[x]==baseline[x] for x in (18,19)),'Smoke slow leaked after field expiry'
        r['errors']=c.errors+v.errors;assert not r['errors'],r['errors'];r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc())
    finally:
        for who in (v,c):
            if who:who.close()
        secrets.token_hex=original;out.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':sys.exit(main())
