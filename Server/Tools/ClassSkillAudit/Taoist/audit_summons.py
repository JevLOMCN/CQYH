"""Exact client/native pet template, AI and reference summon evidence."""
from pathlib import Path
import csv,io,json,sys,hashlib
BASE=Path(__file__).resolve().parent
sys.path.insert(0,str(BASE.parent))
from catalog import ROOT,crypto,rows
def main():
    keys=crypto.load_tables(Path(r'D:/客户端加解密/keys/ws_pos_tables.bin'),None)
    cfg=Path(r'D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config');native=rows('npc.txt');client=[];hashes={}
    for name in ('npc.txt','aura.txt'):
        p=cfg/name;txt,_,_=crypto.source_text(p.read_bytes(),keys);data=list(csv.DictReader(io.StringIO(txt),delimiter='\t'))
        hashes[name]=hashlib.sha256(p.read_bytes()).hexdigest()
        if name=='npc.txt':client=data
        else:auras=[r for r in data if r.get('TemplateID','').startswith(('3024','3025','6069'))]
    names={'月灵','幻灵','月魔','月神'}
    def relevant(r):return r.get('TemplateID') in {str(n) for n in range(9290,9304)} or any(r.get(k) in names for k in ('DisplayName','NameID'))
    pets=rows('pet.txt');ais=rows('new_ai.txt');roots=json.loads((BASE/'audit/roots.json').read_text(encoding='utf-8'))
    refs=[]
    for ref in roots['reference']:
        for t,n in ref['data'].get('节点列表',{}).items():
            if '召唤宠物名字' in n:refs.append({'file':ref['path'],'time':t,'node':n})
    report={'client_hashes':hashes,'native_templates':[r for r in native if relevant(r)],'client_templates':[r for r in client if relevant(r)],'client_auras':auras,'native_pet_rows':[r for r in pets if r.get('ID','').isdigit() and 1<=int(r['ID'])<=8],'native_ai_rows':[r for r in ais if r.get('AIID') in {str(n) for n in range(9290,9304)}],'reference_summons':refs,'gui_verified':False,'ws_verified':False}
    (BASE/'audit/summons.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'client_templates':[(r.get('TemplateID'),r.get('DisplayName')) for r in report['client_templates']],'client_auras':[r['TemplateID'] for r in auras],'reference_nodes':len(refs)},ensure_ascii=True))
if __name__=='__main__':main()
