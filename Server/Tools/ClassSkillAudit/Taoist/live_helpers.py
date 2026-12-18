"""Owned-role fixture helpers with actual WS skill rank acknowledgements."""
from pathlib import Path
import struct,sys
sys.path.insert(0,str(Path(__file__).resolve().parent.parent))
from probe_skills import Tracked,gm,inventory
class Checked(Tracked):
    def __init__(self,job):
        self.book={};super().__init__(job)
    def track(self,k,p):
        super().track(k,p)
        if k==66 and len(p)==58:
            self.npcs.setdefault(struct.unpack_from('<I',p,2)[0],{}).update(host=struct.unpack_from('<I',p,18)[0],max_hp=struct.unpack_from('<I',p,12)[0],pet_level=p[17])
        if k==18:
            assert len(p)>=12 and (len(p)-12)%6==0,'Malformed actual WS skill book'
            self.book={struct.unpack_from('<H',p,a)[0]:{'rune':p[a+4],'level':p[a+5]} for a in range(12,len(p),6)}
        elif k==89 and len(p)>=9 and struct.unpack_from('<I',p,2)[0]==self.role:
            self.book[struct.unpack_from('<H',p,6)[0]]={'rune':0,'level':p[8]}
        elif k==90:self.book.pop(struct.unpack_from('<H',p,2)[0],None)
        elif k==125:self.book.setdefault(struct.unpack_from('<H',p,2)[0],{'rune':0})['level']=p[4]
        elif k==101 and len(p)==6:self.book[struct.unpack_from('<H',p,2)[0]]={'rune':p[4],'level':p[5]}

def equip_owned_weapon_rune(c,skill,rune):
    """Prepare owned physical rune fixture, then use normal equipment requests.

    GM EquipRune only sets a temporary override; it is not persistence evidence.
    Existing MingWen prepares item data, normal unequip/equip registers its GUID
    rune node and dirties equipment for the normal save/load path.
    """
    from native_config import read_table
    assert c.role!=192
    h,rs,e=read_table('D:/1.05/server-runtime-ws/bin/commonconfig/setting/rune.txt')
    choices=[dict(zip(h,r)) for r in rs if len(r)>h.index('RuneSlot') and r[h.index('SpellID')]==str(skill) and r[h.index('RuneSlot')]==str(rune)]
    assert len(choices)==1,('Ambiguous native rune',skill,rune)
    rune_id=int(choices[0]['RuneID']);assert 0<rune_id<65536
    from probe_skills import inventory
    equipped=next(i for i in inventory(c.received) if i['container']==0 and i['slot']==0)
    used={i['slot'] for i in inventory(c.received) if i['container']==1};free=next(i for i in range(40) if i not in used)
    gm(c,f'mingwen {rune_id} 0')
    for source,dest in (((0,0),(1,free)),((1,free),(0,0))):
        mark=len(c.received);c.game.send(struct.pack('<HBBBB',44,*source,*dest));c.drain(.8)
        assert any(k==129 for k,p in c.received[mark:]),'Normal equipment acknowledgement missing'
    assert c.book.get(skill,{}).get('rune')==rune,('Physical rune did not activate',skill,rune,c.book.get(skill))
    return {'rune_id':rune_id,'weapon':equipped['template'],'normal_unequip_equip':True,'gm_item_preparation_only':True}
def learn_owned(c,skill,level):
    assert c.role!=192,'Never use a real role as fixture'
    if skill in c.book:
        gm(c,f'forgetspell {skill}');assert skill not in c.book,'Skill removal not acknowledged'
    at=len(c.received);gm(c,f'learnspell {skill} {level}')
    assert c.book.get(skill,{}).get('level')==level,('Fixture skill rank not acknowledged',skill,level,c.book.get(skill))
    assert any(k==89 and struct.unpack_from('<H',p,6)[0]==skill for k,p in c.received[at:]),'Missing new learn89 acknowledgement'
def learn_book_owned(c,book,skill):
    assert c.role!=192,'Never use a real role as fixture'
    if skill in c.book:
        gm(c,f'forgetspell {skill}');assert skill not in c.book,'Skill removal not acknowledged'
    gm(c,f'additem {book} 1')
    item=next(i for i in inventory(c.received) if i['template']==book and i['container']!=0)
    before=sum(max(1,i['dur']) for i in inventory(c.received) if i['template']==book)
    at=len(c.received);c.game.send(struct.pack('<HBB',45,item['container'],item['slot']));c.drain(1)
    after=sum(max(1,i['dur']) for i in inventory(c.received) if i['template']==book)
    assert before-after==1,('Actual book not consumed once',book,before,after)
    assert c.book.get(skill,{}).get('level')==0,('Book did not teach actual rank0',book,skill,c.book.get(skill))
    assert any(k==89 and struct.unpack_from('<H',p,6)[0]==skill for k,p in c.received[at:]),'No new normal-book learning acknowledgement'
    return {'book':book,'skill':skill,'before':before,'after':after,'acknowledged_level':0}
