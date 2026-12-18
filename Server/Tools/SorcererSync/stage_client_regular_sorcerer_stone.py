"""Stage exactly official item21007 in actual WS normal/fast client tables."""
from pathlib import Path
import sys,json,hashlib
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import ws_settings_sync as crypto

def main():
    target=Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config')
    official=Path(r'D:\1.05\compat-audit-20261127\official-config-recovery-2\decoded')
    out=Path(r'D:\1.05\compat-audit-20261127\rune-seven-20261130\client-21007-candidate');out.mkdir(exist_ok=True)
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    inverse=[bytes(row.index(i) for i in range(256)) for row in keys]
    report={'deployed':False,'only_added_item':21007,'tables':{}}
    sha=lambda b:hashlib.sha256(b).hexdigest()
    for name in ('item.txt','item_fast.txt'):
        path=target/name;raw=path.read_bytes();text,encoding,mode=crypto.source_text(raw,keys);table=crypto.parse_table(text)
        old=[row[:] for row in table.rows];idx=table.headers.index('ID');assert not any(row[idx]=='21007' for row in old)
        source=crypto.parse_table(crypto.decode_text((official/name).read_bytes())[0])
        rows=[dict(zip(source.headers,row)) for row in source.rows if row[source.headers.index('ID')]=='21007'];assert len(rows)==1
        row=rows[0];assert row['Type']=='ITEMTYPE_RUNE' and row['BindType']=='0'
        assert all(h in row for h in table.headers);table.rows.append([row[h] for h in table.headers])
        plain=crypto.serialize(table,encoding);candidate=crypto.decrypt(plain,inverse) if mode=='ws-positional' else plain
        verified=crypto.parse_table(crypto.source_text(candidate,keys)[0]);assert verified.headers==table.headers and verified.preamble==table.preamble and verified.rows==table.rows and verified.rows[:-1]==old
        (out/name).write_bytes(candidate)
        report['tables'][name]={'target':str(path),'before':sha(raw),'after':sha(candidate),'existing_rows_preserved':len(old),'added_name':row['Name'],'type':row['Type'],'bind_type':row['BindType'],'source':str(official/name),'roundtrip':True}
    (out/'manifest.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps(report,ensure_ascii=True))
if __name__=='__main__':main()
