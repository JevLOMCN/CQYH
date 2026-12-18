"""Assert the real cast-phase target and one damage result, not just hit FX."""
from pathlib import Path
import json,struct,subprocess,sys

def main():
    out=Path(sys.argv[1]);rune=int(sys.argv[2]) if len(sys.argv)>2 else 0
    raw=out.with_suffix('.raw.json')
    p=subprocess.run([sys.executable,str(Path(__file__).with_name('probe_skills.py')),str(raw),'--class-id','3','--spells','2041,2059' if rune==0 else '2041','--learn-fixture','--distance-grids','5','--rune',str(rune)])
    data=json.loads(raw.read_text(encoding='utf8'));result={'success':False,'gui_verified':False,'rune':rune,'raw':str(raw),'cases':[]}
    try:
        assert p.returncode==0 and data['completed'],data.get('error')
        for case in data['skills']:
            sid=case['spell'];target=case['target'];casts=[]
            for item in case['combat_hex']:
                b=bytes.fromhex(item['hex'])
                if item['id']==96 and struct.unpack_from('<H',b,8)[0]==sid:
                    casts.append({'targets':[struct.unpack_from('<I',b,15+i*8)[0] for i in range(b[14])],'delays_ms':[struct.unpack_from('<H',b,21+i*8)[0] for i in range(b[14])]})
            hits=[h for h in case['hits'] if h['spell']==sid and h['target']==target]
            result['cases'].append({'spell':sid,'target':target,'casts':casts,'hits':hits,'errors':case['errors']})
            assert len(casts)==1 and casts[0]['targets']==[target],('Cast arrow lacks actual target',sid,casts)
            assert len(hits)==1 and hits[0]['delta']<0,('Expected one actual damage result',sid,hits)
            assert not case['errors'],case['errors']
        result['success']=True
    except Exception as e:result['error']=str(e)
    out.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf8');print(json.dumps(result));return 0 if result['success'] else 1
if __name__=='__main__':sys.exit(main())
