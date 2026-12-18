"""Extract actual next-module player formula into an isolated native harness."""
from pathlib import Path
import json,re,sys,hashlib
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from catalog import rows

def main():
    source=HERE/'next-version/mage_skills.cpp'
    text=source.read_text(encoding='utf8')
    match=re.search(r'            const INT64 attack=.*\n            bullet->SetX\(p.m_nX\[2\].*;',text)
    assert match,'Expected player formula not found; inspect next module'
    cases=[]
    for row in rows('spell_var.txt'):
        if not ((row.get('ID') in ('25590','25591','25592') and row.get('RuneSlotID')=='0')
                or (row.get('ID')=='2559' and row.get('RuneSlotID') in ('1','2','3'))):continue
        values={row.get('Variable'+str(i)):row.get('Value'+str(i)) for i in range(1,13)}
        p=[int(values['X'+str(i)]) for i in range(1,5)]
        assert p[1]>0 and p[1]==2*p[3],('Review unexpected authored ratio',row['ID'],p)
        cases.append(p)
    assert len(cases)==24
    cpp='''#include <algorithm>
#include <cstdio>
using INT64=long long;
struct ExtraParam { int m_nX[4]; };
struct Bullet { INT64 x; INT64 GetX(){return x;} void SetX(INT64 value){x=value;} };
void ActualPlayerFormula(Bullet* bullet,const ExtraParam& p)
{
'''+match.group(0)+'''
}
int main()
{
    const ExtraParam cases[]={
'''+',\n'.join('        {{'+','.join(map(str,p))+'}}' for p in cases)+'''
    };
    int checked=0,oldFailures=0;
    for(const auto& p:cases)for(INT64 base=0;base<=4096;++base)
    {
        Bullet b{p.m_nX[0]+base*p.m_nX[1]/10000};
        const INT64 expected=p.m_nX[2]+base*p.m_nX[3]/10000;
        ActualPlayerFormula(&b,p);
        if(b.x!=expected){std::printf("FAIL base=%lld expected=%lld actual=%lld\\n",base,expected,b.x);return 1;}
        if(p.m_nX[2]!=expected)++oldFailures;
        ++checked;
    }
    if(oldFailures==0)return 2;
    std::printf("{\\"success\\":true,\\"native_formula_cases\\":%d,\\"old_zero_random_failures\\":%d,\\"ws_verified\\":false}\\n",checked,oldFailures);
    return 0;
}
'''
    folder=HERE/'native-tests';folder.mkdir(exist_ok=True)
    (folder/'player_formula.cpp').write_text(cpp,encoding='utf8')
    (folder/'input-manifest.json').write_text(json.dumps(dict(module_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
                  formula=match.group(0),authored_parameter_sets=cases,kind='Actual formula isolated native execution; not WS'),indent=2),encoding='utf8')
    print(folder)

if __name__=='__main__':main()
