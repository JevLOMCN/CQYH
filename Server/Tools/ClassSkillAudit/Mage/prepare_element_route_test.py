"""Extract actual Committed code; test ordinary rune branches in a native fixture."""
import hashlib
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent


def extract(source, signature):
    start = source.index(signature)
    pos = source.index('{', start) + 1
    depth = 1
    end = pos
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


def main():
    path = HERE / 'lifecycle-version/mage_skills.cpp'
    source = path.read_text(encoding='utf8')
    fixture = r'''
#include <map>
#include <algorithm>
#include <cstdio>
using UINT32=unsigned;using INT32=int;
#define CONVERT_TIME(x) ((x)*16/1000)
#define TRUE 1
enum {qssPassiveBegin=10,qssPassiveEnd=20};
struct ExtraParam {int m_nX[4]={};};
struct CAuraInstance {int id,count;int GetStackCount(){return count;}};
struct CSpell {int rune=0,level=0;ExtraParam p;int GetRuneSlot(){return rune;}int GetLevel(){return level;}ExtraParam* GetExParam(){return &p;}};
struct CSpellSet {CSpell data;int slot=10;int GetLevel(){return data.level;}int GetEquipSlot(){return slot;}CSpell* GetSpell(){return &data;}};
struct Book {CSpellSet set;bool learned=true;CSpellSet* GetSpellSet(int){return learned?&set:nullptr;}};
struct CCharacter {Book book;std::map<int,CAuraInstance> auras;bool mage=true;Book& GetSpellBook(){return book;}UINT32 GetObjID(){return 7;}CAuraInstance* GetFirstAura(int id){auto i=auras.find(id);return i==auras.end()?nullptr:&i->second;}void RemoveAura(CAuraInstance* a,int){auras.erase(a->id);}};
struct CSpellInstance {int id=2531,serial=1;int GetID(){return id;}int GetSpellSerial(){return serial;}};
struct CSpellConfig {static CSpellConfig& GetInstance(){static CSpellConfig c;return c;}void* FindAuraTemplate(int){return this;}};
struct CGameWorld {static CGameWorld& GetInstance(){static CGameWorld w;return w;}UINT32 GetGameFrame(){return 100;}};
bool Mage(CCharacter* c){return c&&c->mage;}
bool State(CCharacter* c,int id,ExtraParam,int,int,int count=1,int=0){c->auras[id]={id,count};return true;}
'''
    actual = '\n'.join(extract(source, sig) for sig in (
        'bool OrdinaryElementRoute(', 'int ElementRoot(', 'void Committed('))
    rates = source[source.index('struct ElementRate'):source.index('bool OrdinaryElementRoute(')]
    tests = r'''
int main(){int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::printf("FAIL line%d\n",__LINE__);return 1;}}while(0)
    const int roots[]={2531,2537,2533},counters[]={25580,25582,25581};
    const int special[]={-1,0,2,1},coefficients[]={11000,14000,17000,20000};
    for(int rank=0;rank<4;++rank)for(int rune=0;rune<4;++rune)for(int element=0;element<3;++element){
        CCharacter owner;auto& p=owner.book.set.data;p.level=rank;p.rune=rune;p.p.m_nX[0]=coefficients[rank];
        ElementRates().clear();CSpellInstance cast;cast.id=roots[element];
        const bool ordinary=element!=special[rune];CHECK(OrdinaryElementRoute(rune,element)==ordinary);
        for(int n=1;n<=4;++n){cast.serial=n;Committed(&owner,&cast);
            if(ordinary&&n<4){CHECK(owner.GetFirstAura(counters[element]));CHECK(owner.GetFirstAura(counters[element])->count==n);CHECK(ElementRates().empty());}
            else if(ordinary){CHECK(owner.auras.empty());CHECK(ElementRates().at({7,n}).rate==coefficients[rank]);}
            else {CHECK(owner.auras.empty());CHECK(ElementRates().empty());}
        }
    }
    for(int rune=1;rune<4;++rune){CCharacter owner;owner.book.set.data.rune=rune;owner.book.set.data.p.m_nX[0]=14000;
        const int normal=(special[rune]+1)%3;CSpellInstance cast;cast.id=roots[normal];ElementRates().clear();
        for(int n=1;n<=3;++n){cast.serial=n;Committed(&owner,&cast);}CHECK(owner.GetFirstAura(counters[normal])->count==3);
        cast.id=roots[special[rune]];cast.serial=4;Committed(&owner,&cast);CHECK(owner.auras.empty());
        cast.id=roots[normal];cast.serial=5;Committed(&owner,&cast);CHECK(owner.GetFirstAura(counters[normal])->count==1);CHECK(ElementRates().empty());
    }
    for(int mode=0;mode<3;++mode){CCharacter owner;CSpellInstance cast;ElementRates().clear();
        if(mode==0)owner.book.learned=false;if(mode==1)owner.book.set.slot=0;if(mode==2)owner.mage=false;
        for(int n=1;n<=4;++n){cast.serial=n;Committed(&owner,&cast);}CHECK(owner.auras.empty());CHECK(ElementRates().empty());
    }
    CHECK(!OrdinaryElementRoute(-1,0));CHECK(!OrdinaryElementRoute(4,0));CHECK(!OrdinaryElementRoute(0,3));
    std::printf("{\"success\":true,\"element_route_checks\":%d,\"ws_verified\":false}\n",checks);return 0;
}
'''
    (HERE / 'native-tests/element_routes.cpp').write_text(fixture + rates + actual + tests, encoding='utf8')
    (HERE / 'native-tests/element_routes-source.json').write_text(json.dumps(dict(
        module_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
        scope='Actual Committed and route code, isolated aura/book fixtures; not GS integration or WS',
        ws_verified=False), indent=2), encoding='utf8')


if __name__ == '__main__':
    main()
