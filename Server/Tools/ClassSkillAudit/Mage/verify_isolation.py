"""Independent candidate delta guard; no runtime changes/connections."""
from pathlib import Path
import hashlib,json,struct,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from catalog import ROOT
from native_config import read_table

def main():
    setting=ROOT/'setting';candidate=Path(sys.argv[1]) if len(sys.argv)>1 else HERE/'basic-fireball-candidate'
    h,rs,_=read_table(setting/'spell.txt');ch,cs,_=read_table(candidate/'spell.txt')
    assert h==ch and len(rs)==len(cs)
    allowed={2555:{'OnPrepare','BeforeEffect'},
             2552:{'OnExCast1','BeforeEffect','HardTime','HardTimeAffectedByCharLevel'},
             2553:{'OnExCast1','OnExCast2','OnExCast3','BeforeEffect','HardTime','HardTimeAffectedByCharLevel'},
             2551:{'OnExCast1'},2560:{'OnPrepare','OnCast','OnExCast1'},
             25600:{'OnCast'},25601:{'OnCast'},2554:{'OnExCast1','MaxGrids','MaxDistance'},
             2557:{'CastType','LockType','TargetObjectType','TargetRelationship','OnExCast1','ExCastTime1','HardTime','HardTimeAffectedByCharLevel'},
             2559:{'OnExCast1'},25590:{'BeforeEffect','MaxTargetCount','ElementaryType','TrigEvent'},
             25591:{'BeforeEffect','MaxTargetCount','ElementaryType','TrigEvent'},25592:{'BeforeEffect','MaxTargetCount','ElementaryType','TrigEvent'},2738:{'OnEquip'}}
    deltas=[]
    for old,new in zip(rs,cs):
        assert len(old)==len(new)
        if old==new:continue
        sid=int(old[h.index('SpellCommonAttribute.ID')]);assert sid in allowed
        for i,(a,b) in enumerate(zip(old,new)):
            if a!=b:
                field=h[i].removeprefix('SpellCommonAttribute.')
                assert field in allowed[sid],(sid,field)
                deltas.append(dict(id=sid,field=field,old=a,new=b))
    before=(setting/'modifier_tree.mdf').read_bytes()
    after=(candidate/'modifier_tree.mdf').read_bytes()
    count=struct.unpack_from('<i',before,8)[0];newcount=struct.unpack_from('<i',after,8)[0]
    assert after[:8]==before[:8] and after[12:len(before)]==before[12:]
    assert newcount>count and len(after)==12+newcount*3236
    for ident in range(count,newcount):
        label=after[12+ident*3236+24:12+ident*3236+152].split(b'\0')[0]
        assert label.startswith(b'Mage_'),(ident,label)
    new_auras=[]
    if (candidate/'aura.txt').exists():
        ah,ar,_=read_table(setting/'aura.txt');bh,br,_=read_table(candidate/'aura.txt')
        assert ah==bh and br[:len(ar)]==ar,'Existing aura row changed'
        for row in br[len(ar):]:
            aid=int(row[ah.index('TemplateID')]);assert aid in (25540,25541,25571,25572,25573,25574,25580,25581,25582,25583,25584,25585,25586,25587,25588,25589,25510,25511,25590,25593,25594,25595,27380) + tuple(range(25512,25522)) + (25525,25533)
            new_auras.append(aid)
    cost_rows=0
    missile_cells=0
    if (candidate/'missile.txt').exists():
        mh,mr,_=read_table(setting/'missile.txt');nh,nr,_=read_table(candidate/'missile.txt')
        assert mh==nh and len(mr)==len(nr)
        for old,new in zip(mr,nr):
            if old==new:continue
            assert int(old[mh.index('ID')]) in range(25590,25596)
            for i,(a,b) in enumerate(zip(old,new)):
                if a!=b:
                    assert mh[i] in ('OnTimeupID','OnCreateID','OnCollisionID')
                    missile_cells+=1
    if (candidate/'spell_var.txt').exists():
        vh,vr,_=read_table(setting/'spell_var.txt');wh,wr,_=read_table(candidate/'spell_var.txt')
        assert vh==wh and len(vr)==len(wr)
        for old,new in zip(vr,wr):
            if old==new:continue
            assert old[vh.index('ID')]=='2557'
            slot=next(i for i in range(1,13) if new[vh.index('Variable'+str(i))]=='satInitialCostValue')
            for i,(a,b) in enumerate(zip(old,new)):
                if a!=b:assert vh[i] in ('Variable'+str(slot),'Value'+str(slot))
            assert int(new[vh.index('Value'+str(slot))])==[4,8,11,15][int(new[vh.index('Level')])]
            cost_rows+=1
    report=dict(success=True,runtime_unchanged=True,candidate=str(candidate),new_nodes=newcount-count,new_auras=new_auras,cost_rows=cost_rows,missile_cells=missile_cells,verified='Only allowed mage cells, additive aura rows and appended Mage MDF nodes differ',
                deltas=deltas,input_sha256={n:hashlib.sha256((setting/n).read_bytes()).hexdigest()
                                          for n in ('spell.txt','modifier_tree.mdf')},
                gui_verified=False,ws_verified=False)
    (candidate/'isolation-verification.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    print(json.dumps(dict(success=True,cells=len(deltas),new_nodes=newcount-count)))

if __name__=='__main__':main()
