"""Derive shop display binding from the exact native tables loaded by this runtime."""
import csv
from pathlib import Path

def binding_types(settings):
    result={}
    for name in ('item.txt','item_armor.txt'):
        raw=(Path(settings)/name).read_bytes()
        if raw.startswith((b'\xff\xfe',b'\xfe\xff')):text=raw.decode('utf-16')
        else:
            try:text=raw.decode('utf-8-sig')
            except UnicodeDecodeError:text=raw.decode('gb18030')
        rows=csv.DictReader(text.splitlines(),delimiter='\t')
        if not rows.fieldnames or not {'ID','BindType'}<=set(rows.fieldnames):raise ValueError('Missing item binding columns in '+name)
        for row in rows:
            try:ident=int(row['ID']);kind=int(row['BindType'] or '0')
            except (ValueError,TypeError):continue
            if not 0<ident<=0x7fffffff or kind not in (0,1,2,3,4,10):continue
            if ident in result and result[ident]!=kind:raise ValueError('Conflicting native binding type for item '+str(ident))
            result[ident]=kind
    if not result:raise ValueError('No authoritative native item binding data')
    return result

def prepare(runtime):
    runtime=Path(runtime)
    values=binding_types(runtime/'bin/commonconfig/setting')
    target=runtime/'bin/item-bind-types.txt'
    content=''.join(str(i)+' '+str(values[i])+'\n' for i in sorted(values))
    # Rebuild on each start so shop displays match the server's current settings.
    target.write_text(content,encoding='ascii')
    return len(values)
