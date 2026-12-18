"""Fill real monster portrait references and enable the existing tracking UI.

No spawn time, identity, route, handbook entry or monster balance is fabricated.
Every selected texture must exist in the read-only client's exported packages.
"""
from argparse import ArgumentParser
from collections import defaultdict
import csv
from hashlib import sha256
import json
from pathlib import Path
import re


def read_table(path):
    raw=Path(path).read_bytes()
    codec='utf-16' if raw.startswith((b'\xff\xfe',b'\xfe\xff')) else 'utf-8-sig'
    text=raw.decode(codec)
    rows=list(csv.reader(text.splitlines(),delimiter='\t'))
    return raw,text,rows


# Explicit same-archetype skin variants, reviewed against client AvatarTemplate.
# These are portraits only, never NPC, handbook or gameplay ID substitutions.
PORTRAIT_DONORS={5639:855,5640:3132,1556:2576,1557:2585,1558:2581,
                 1559:2793,1560:2793,1561:2794,1562:1525}
EXPLICIT_TEXTURES={2750:'MMOUIFaceIcon.NPC.Ele_Ice_King',
                   2751:'MMOUIFaceIcon.NPC.Ele_Fire_King',
                   2752:'MMOUIFaceIcon.NPC.Ele_Void_King'}
FALLBACK='MMOUIFaceIcon.NPC.defaultmonster'


def skin_model(model):
    # Only the explicit alternate-skin suffix is removed. Anatomical numbers
    # such as Spider_03 and Spider_08 must never be treated as the same actor.
    model=re.sub(r'_[A-Z](?:_\d)?$','',model)
    return re.sub(r'(?<=_\d\d)_\d$','',model)


def project(source,npc_path,handbook_path,exports_path,output,report):
    raw,text,rows=read_table(source)
    _,_,npc_rows=read_table(npc_path)
    npcs={int(r[0]):dict(zip(npc_rows[0],r)) for r in npc_rows[2:] if r[0].isdigit()}
    _,_,hb_rows=read_table(handbook_path)
    portraits=defaultdict(set)
    models=defaultdict(set)
    skins=defaultdict(set)
    for values in hb_rows[2:]:
        h=dict(zip(hb_rows[0],values))
        if not h.get('HandbookType','').lower().startswith('htnpc_'):continue
        icon=h.get('Icon','')
        if not icon.startswith('img://'):continue
        for value in re.findall(r'\d+',h.get('ID','')):
            identity=int(value)
            portraits[identity].add(icon)
            model=npcs.get(identity,{}).get('AvatarTemplate')
            if model:
                models[model].add(icon)
                skins[skin_model(model)].add(icon)
    available={r['path'].lower() for r in json.loads(Path(exports_path).read_text('utf8'))}
    assert FALLBACK.lower() in available
    changes=[]
    field={name:i for i,name in enumerate(rows[0]) if name}
    for values in rows[2:]:
        r=dict(zip(rows[0],values))
        if r['NPC_Type'] not in ('elite','Boss') or r['NPC_ID']=='0':continue
        identity=int(r['NPC_ID']);actor=npcs.get(identity,{})
        change={'npc':identity,'scene':int(r['Scene_ID']),'name':r['NPC_Name']}
        # Existing nonzero modes (including authored mode 2) retain their
        # original behavior; only the disabled flag needs enabling.
        if not r['Trace'].isdigit() or int(r['Trace'])==0:
            values[field['Trace']]='1';change['trace']=[r['Trace'],'1']
        if not r['Change_Icon'] or r['Change_Icon']=='0':
            choices=portraits[identity] or models[actor.get('AvatarTemplate')]
            kind='exact-client-model'
            if len(choices)!=1:
                choices=skins[skin_model(actor.get('AvatarTemplate',''))]
                kind='same-model-alternate-skin'
            if len(choices)!=1 and identity in EXPLICIT_TEXTURES:
                choices={'img://'+EXPLICIT_TEXTURES[identity]};kind='explicit-client-texture'
            if len(choices)!=1 and identity in PORTRAIT_DONORS:
                donor=PORTRAIT_DONORS[identity]
                choices=portraits[donor] or models[npcs.get(donor,{}).get('AvatarTemplate')]
                kind='reviewed-same-archetype'
                change['portrait_donor']=donor
                if actor.get('AvatarTemplate','').split('.')[0]!=npcs.get(donor,{}).get('AvatarTemplate','').split('.')[0]:
                    raise ValueError(('Portrait donor belongs to another model family',identity,donor))
            if len(choices)==1:
                icon=next(iter(choices))
                if icon[6:].lower() not in available:
                    raise ValueError(('Missing portrait texture',identity,icon))
            else:
                icon='img://'+FALLBACK;kind='explicit-generic-monster-fallback'
            values[field['Change_Icon']]=icon
            change.update(icon=icon,portrait_source=kind,model=actor.get('AvatarTemplate'))
        if len(change)>3:changes.append(change)
    newline='\r\n' if '\r\n' in text else '\n'
    candidate=newline.join('\t'.join(r) for r in rows)+newline
    if raw.startswith(b'\xff\xfe'):result=b'\xff\xfe'+candidate.encode('utf-16le')
    elif raw.startswith(b'\xfe\xff'):result=b'\xfe\xff'+candidate.encode('utf-16be')
    else:result=(b'\xef\xbb\xbf' if raw.startswith(b'\xef\xbb\xbf') else b'')+candidate.encode('utf8')
    Path(output).parent.mkdir(parents=True,exist_ok=True);Path(output).write_bytes(result)
    evidence={'source_sha256':sha256(raw).hexdigest().upper(),'sha256':sha256(result).hexdigest().upper(),
              'rows':len(rows)-2,'changes':changes,'all_new_texture_references_exist':True,
              'only_existing_fields_changed':['Trace','Change_Icon'],'spawn_identity_routes_unchanged':True}
    Path(report).write_text(json.dumps(evidence,ensure_ascii=False,indent=2)+'\n','utf8')
    print('Portraits filled:',sum('icon' in c for c in changes),'tracking enabled:',sum('trace' in c for c in changes),
          'generic fallback rows:',sum(c.get('portrait_source')=='explicit-generic-monster-fallback' for c in changes))


if __name__=='__main__':
    p=ArgumentParser();p.add_argument('--source',required=True);p.add_argument('--npc',required=True)
    p.add_argument('--handbook',required=True);p.add_argument('--exports',required=True)
    p.add_argument('--output',required=True);p.add_argument('--report',required=True)
    args=p.parse_args();project(args.source,args.npc,args.handbook,args.exports,args.output,args.report)
