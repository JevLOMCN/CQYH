"""Preserve each shot's existing X layout; restore evasive-shot rune states."""
from pathlib import Path
import csv,io,json,hashlib,struct
from native_config import Modifiers,read_table,write_table
from catalog import ROOT,crypto
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    source=BASE/'archer-mark-push-candidate';out=BASE/'archer-shots-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(source/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0),yes=0,no=0):
        n=tree.node(kind,key,params,'Archer_Shot');tree.link(n,yes=yes,no=no);return n
    damage={}
    for sid,runes in ((2041,3),(2048,5),(2050,3),(2055,1),(2056,5)):
        for rune in range(runes):
            if sid==2041:flat,coef=(1,'X1'),10000
            elif sid==2056:flat,coef=(1,'X1'),(2,'X2')
            else:flat,coef=(2,'X2') if rune==0 or sid==2055 or sid==2048 and rune in (1,2) else (3,'X3'),(1,'X1')
            n=node(1,1,(flat,coef,0))
            if sid==2041 and rune==1:
                extra=node(1,1,((2,'X2'),10000,0));normal=node(1,44,no=extra)
                tree.link(n,next=node(1,22,(2,4095,0),yes=normal))
            damage[sid,rune]=n
    evasion={}
    agile=node(0,1,(21,(3,'X3'),0));speed=tree.chain([node(0,2,(18,(3,'X3'),0)),node(0,2,(19,(3,'X3'),0))])
    for rune in range(5):
        dash=node(0,8,(-4,100,0))
        if rune in (1,4):tree.link(dash,yes=node(0,69,(20560 if rune==1 else 20564,0,2000 if rune==1 else 3000)))
        near=node(0,106,(512,0,0),yes=dash)
        shot=node(0,79,yes=node(0,5));tree.link(shot,next=near)
        if rune==2:
            refill=node(0,69,(20513,0,72000000))
            refill=node(0,226,(2051,3,0),yes=node(0,69,(20512,0,72000000)),no=refill)
            refill=node(0,226,(2051,1,0),yes=node(0,69,(20517,0,72000000)),no=refill)
            tree.link(near,next=node(0,142,(4,2051,0),yes=refill))
        evasion[rune]=shot
    # Arrow Rain explicitly excludes souls; preserve existing nodes and narrow only its callback mask.
    for i in range(tree.count):
        off=12+i*3236
        kind,_,_,_,_,key=struct.unpack_from('<6i',tree.blob,off)
        if kind==1 and key==36 and tree.blob[off+24:off+152].split(b'\0')[0].startswith(b'Archer_FocusCheck'):
            if tree.blob[off+156:off+1180].split(b'\0')[0]==b'2045':
                tree.blob[off+1184:off+2208]=b'7'+bytes(1023)
    # The narrowed callback is an intentional edit to a previous candidate, not a legacy live node.
    tree.original=bytes(tree.blob[:12+tree.count*3236])
    sh,sr,se=read_table(source/'spell.txt')
    for row in sr:
        if len(row)<len(sh):continue
        sid=int(row[sh.index('SpellCommonAttribute.ID')]) if row[sh.index('SpellCommonAttribute.ID')].isdigit() else -1
        rune=int(row[sh.index('SpellCommonAttribute.RuneSlotID')]) if row[sh.index('SpellCommonAttribute.RuneSlotID')].isdigit() else -1
        if (sid,rune) in damage:row[sh.index('SpellCommonAttribute.BeforeEffect')]=str(damage[sid,rune])
        if sid==2056:row[sh.index('SpellCommonAttribute.OnExCast1')]=str(evasion[rune])
    vh,vr,ve=read_table(source/'spell_var.txt')
    for row in vr:
        if len(row)<len(vh) or row[vh.index('ID')]!='2056' or row[vh.index('RuneSlotID')]!='1':continue
        assert 'X3' not in row
        rank=int(row[vh.index('Level')]);i=next(i for i in range(1,13) if not row[vh.index('Variable'+str(i))])
        row[vh.index('Variable'+str(i))]='X3';row[vh.index('Value'+str(i))]=str([10,15,20,25][rank])
    ah,ar,ae=read_table(source/'aura.txt')
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),keys)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for ident in (20560,20562,20564):
        assert not any(len(r)>ah.index('TemplateID') and r[ah.index('TemplateID')]==str(ident) for r in ar)
        r={k:'0' for k in ah};r.update({k:v for k,v in client[str(ident)].items() if k in r and v!=''})
        r.update(TemplateID=str(ident),Group=str(ident),Category='1',TimeCover='1',StackResetTime='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',Interval='0',CanDispel='0',OnAppendID=str(agile if ident==20560 else speed if ident==20564 else 0))
        ar.append([r[k] for k in ah])
    for name,h,rs,enc in [('spell.txt',sh,sr,se),('spell_var.txt',vh,vr,ve),('aura.txt',ah,ar,ae)]:write_table(out/name,h,rs,enc)
    tree.write(out/'modifier_tree.mdf')
    manifest={'staged_only':True,'nodes':tree.added,'basis':'Existing WS X layouts retain flat+coefficient separately. Tiger Tamer X2 only ordinary NPC bonus. Flash Spirit agility from reference rank10/15/20/25 for2s. Clear Mind fills the equipped Focus rune phase. Returning Wind native saved15s event cooldown and visual20562. Gale uses existing X3 percentage speed for3s; this differs from reference fixed-frame reduction and follows current client variables. Arrow Rain excludes Focus callbacks.',
      'input_hashes':{n:hashlib.sha256((ROOT/'setting'/n).read_bytes()).hexdigest() for n in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf')}}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(str(out))
if __name__=='__main__':main()
