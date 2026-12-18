"""Read actual learning routes; do not call a hidden placeholder a playable root."""
from pathlib import Path
import csv,io,json,hashlib,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from catalog import ROOT,crypto,rows
def main():
    root=json.loads((BASE/'audit/roots.json').read_text(encoding='utf-8'));ids={str(r['id']) for r in root['roots']};p='SpellCommonAttribute.'
    native=rows('spell.txt');variables=rows('spell_var.txt');items=rows('item.txt');progress=rows('spell_progress.txt')
    path=Path(r'D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/item.txt');keys=crypto.load_tables(Path(r'D:/客户端加解密/keys/ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(path.read_bytes(),keys);client=list(csv.DictReader(io.StringIO(text),delimiter='\t'))
    records=[]
    for sid in sorted(ids,key=int):
        n=next((r for r in native if r.get(p+'ID')==sid and r.get(p+'RuneSlotID')=='0'),{})
        def books(rs):return [{k:r.get(k) for k in ['ID','Name','Type','SubType','SpellID','RequireLevel','RequireClass']} for r in rs if r.get('SpellID')==sid and r.get('Type')=='ITEMTYPE_SPELLBOOK']
        native_books=books(items);client_books=books(client)
        auto=bool(n and n.get(p+'CanEquip')=='1' and (n.get('ClientCommonAttribute.ShowUIWhenUnlearn')=='1' or sid=='3002'))
        records.append({'id':int(sid),'native_exists':bool(n),'auto_learning_eligible':auto,'native_books':native_books,'client_books':client_books,'variable_levels':sorted({int(r['Level']) for r in variables if r.get('ID')==sid and r.get('RuneSlotID')=='0' and r.get('Level','').isdigit()}),'progress_rows':[r for r in progress if r.get('SpellID')==sid],'entry_status':'native auto/book route exists' if auto or native_books else 'not in auto/direct books; other scripted route not established','verified_by_real_use':False})
    result={'client_item_sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'runtime_hashes':{n:hashlib.sha256((ROOT/'setting'/n).read_bytes()).hexdigest() for n in ['spell.txt','spell_var.txt','item.txt','spell_progress.txt']},'records':records,'warning':'No auto/book route is not proof of an unused skill; scripted/quest acquisition must be traced separately. GM acceptance is not qualification evidence.','ws_verified':False,'gui_verified':False}
    (BASE/'audit/acquisition.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'roots':len(records),'without_native_auto_book':[r['id'] for r in records if not r['auto_learning_eligible'] and not r['native_books']],'basic_books':{r['id']:r['native_books'] for r in records if r['id'] in (3019,3028)}},ensure_ascii=True))
if __name__=='__main__':main()
