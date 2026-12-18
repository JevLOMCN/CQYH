"""Two real targets hit by the same natural Spirit60550 area event."""
from pathlib import Path
import argparse,json,secrets,struct,sys,time,traceback
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from live_helpers import Checked,learn_owned,learn_book_owned,equip_owned_weapon_rune
from probe_skills import gm,spawn_owned_npc,wait_for_private_players
from probe_archer_mines import jump
from probe_archer_reactive import cast
from probe_rogue_core import point_cast
from probe_core import equip
from probe_pet import enter_private
class Timed(Checked):
    def __init__(self):self.effects=[];super().__init__(4)
    def track(self,k,p):
        super().track(k,p)
        if k==97:self.effects.append({'time':time.monotonic(),'caster':struct.unpack_from('<I',p,2)[0],'spell':struct.unpack_from('<H',p,6)[0],'serial':p[10:13].hex(),'target':struct.unpack_from('<I',p,13)[0],'delta':struct.unpack_from('<i',p,17)[0],'hex':p.hex(),'caster_xy':self.actors.get(struct.unpack_from('<I',p,2)[0]),'target_xy':self.actors.get(struct.unpack_from('<I',p,13)[0]),'target_positions':{str(o):self.actors.get(o) for o in getattr(self,'area_targets',set()) if o not in self.dead}})
def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--player-targets',action='store_true');p.add_argument('--window-confirmed',action='store_true');a=p.parse_args();assert a.window_confirmed
    c=None;defenders=[];targets=set();r={'success':False,'owned_roles_only':True,'gui_verified':False,'rng_override':False,'player_targets':a.player_targets};old=secrets.token_hex;secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else old(n)
    try:
        c=Timed();r['owner']=c.role;assert c.role!=192
        gm(c,'level 60');gm(c,'fullhp');gm(c,'fullmp');enter_private(c);jump(c,32592,3536);gm(c,'god 1');equip(c,99900027);gm(c,'additem 40103 30')
        assert not {o for o in c.actors if o>>28==0}-{c.role},'Foreign role'
        for sid in (3101,3022):
            if sid in c.book:gm(c,f'forgetspell {sid}')
        learn_owned(c,3028,0);r['book']=learn_book_owned(c,33008,3008);r['rune_fixture']=equip_owned_weapon_rune(c,3008,3)
        # Authored Char235 threshold is300*petLevel: level0 only has its
        # random-zero boundary, unsuitable for a short positive ring test.
        # Normal save/re-entry applies the real level60 career skill sync;
        # never set pet level or force the area skill.
        c.received.clear();c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,seconds=20);assert c.wait(1004)
        c.actors.clear();c.npcs.clear();c.dead.clear();c.received.clear();c.enter();c.drain(1)
        if c.scene!=174:enter_private(c)
        jump(c,32592,3536);gm(c,'god 1')
        for sid in (3101,3022):
            if sid in c.book:gm(c,f'forgetspell {sid}')
        r['casting_book']=dict(c.book.get(3008,{}));assert c.book.get(3008,{}).get('rune')==3
        point_cast(c,3008,*c.position);c.drain(3);pet=next(o for o,n in c.npcs.items() if n.get('host')==c.role and n.get('template')==9299 and o in c.actors);r['pet_metadata']=dict(c.npcs[pet]);r['pet']=pet
        if a.player_targets:
            gm(c,'pk 3')
            for _ in range(2):
                v=Checked(0);defenders.append(v);assert v.role!=192
                gm(v,'level 60');gm(v,'fullhp');gm(v,'pk 3');enter_private(v);jump(v,32624,3600);targets.add(v.role)
            c.drain(.5);wait_for_private_players((c,*defenders));r['defender_positions']={str(v.role):v.position for v in defenders};r['defender_invincible']=False
        else:
            for _ in range(2):targets.add(spawn_owned_npc(c,951))
        c.area_targets=targets
        r['targets']=sorted(targets);mark=len(c.effects);started=time.monotonic();until=started+60;next_cast=started;serial=1;group=None
        while time.monotonic()<until:
            if a.player_targets and len(targets-c.dead)<2:break
            if not a.player_targets:
                while len(targets-c.dead)<2:targets.add(spawn_owned_npc(c,951))
            if time.monotonic()>=next_cast:
                live=targets-c.dead
                if not live:break
                cast(c,3028,min(live),serial);serial+=1;next_cast=time.monotonic()+4
            c.drain(.05)
            related=[h for h in c.effects[mark:] if h['caster']==pet and h['spell'] in (6055,60550) and h['target'] in targets and h['delta']<0]
            area=[h for h in related if h['spell']==60550]
            for first in area:
                current=[h for h in related if h['serial']==first['serial'] and abs(h['time']-first['time'])<.15]
                if len({h['target'] for h in current})>=2:group=current;break
            if group:break
        r['targets']=sorted(targets);r['area_group']=group;r['all_pet_effects']=[{**h,'time':h['time']-started} for h in c.effects[mark:] if h['caster']==pet]
        assert group,'No natural attack damaged primary and another target through60550 within bounded window'
        r['proof_scope']='One natural pet attack:6055 primary plus60550 another target;60550 alone target cap not quantified.'
        r['same_event_span_seconds']=max(h['time'] for h in group)-min(h['time'] for h in group);r['errors']=[e for e in c.errors if e!='Game returned error 9473'];assert not r['errors'],r['errors']
        c.game.send(struct.pack('<HI',1007,0x5812));assert c.wait(1010);r['success']=True
    except Exception as exc:r.update(error=str(exc),traceback=traceback.format_exc(),errors=c.errors if c else [])
    finally:
        if c:
            for obj in (targets-c.dead if not a.player_targets else set()):
                try:gm(c,f'kill {obj}')
                except Exception:pass
            c.close()
        for v in defenders:v.close()
        secrets.token_hex=old;a.output.write_text(json.dumps(r,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(r,ensure_ascii=True));return 0 if r['success'] else 1
if __name__=='__main__':raise SystemExit(main())
