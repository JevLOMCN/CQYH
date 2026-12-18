"""Execute extracted rune Committed/Resolve methods with isolated native fixtures."""
from pathlib import Path
import hashlib,json,sys
from prepare_element_route_test import extract
HERE=Path(__file__).resolve().parent


def main():
    path=HERE/(sys.argv[1] if len(sys.argv)>1 else 'runes-version')/'mage_skills.cpp';source=path.read_text(encoding='utf8')
    old=(HERE/'native-tests/element_routes.cpp').read_text(encoding='utf8')
    fixture=old[:old.index('struct ElementRate')]
    if 'Actual WS2558 is learned-passive' in source or 'Learned passive: normal WS' in source:
        fixture=fixture.replace('int slot=10;', 'int slot=-1;')
    fixture=fixture.replace('struct CAuraInstance {int id,count;', 'struct CAuraInstance {int id,count;int value=0;')
    fixture=fixture.replace('bool mage=true;', 'bool mage=true;bool dead=false;bool IsDead(){return dead;}')
    fixture=fixture.replace('void RemoveAura(CAuraInstance* a,int){auras.erase(a->id);}',
        'void RemoveAura(CAuraInstance* a,int){auras.erase(a->id);}bool AppendAura(void* data,CCharacter*,UINT32,ExtraParam* p,int,int,int,int){int id=(int)(size_t)data;auras[id]={id,1,p->m_nX[0]};return true;}')
    fixture=fixture.replace('void* FindAuraTemplate(int){return this;}', 'void* FindAuraTemplate(int id){return (void*)(size_t)id;}')
    fixture=fixture.replace('UINT32 GetGameFrame(){return 100;}', 'CCharacter* owner=nullptr;CCharacter* FindValidCharacter(UINT32){return owner;}UINT32 GetGameFrame(){return 100;}')
    fixture=fixture.replace('int id,ExtraParam,int,int,int count=1,int=0){c->auras[id]={id,count};',
                            'int id,ExtraParam p,int,int,int count=1,int=0){c->auras[id]={id,count,p.m_nX[0]};')
    fixture+='\nusing CAura=void;\nstruct CBullet {int id,hp=-10;CCharacter* target;int GetSpellID(){return id;}int GetTargetHpChangeValue(){return hp;}UINT32 GetCasterID(){return 7;}CCharacter* GetTarget(){return target;}};\n'
    rates=source[source.index('struct ElementRate'):source.index('bool OrdinaryElementRoute(')]
    actual='\n'.join(extract(source,s) for s in ('bool OrdinaryElementRoute(', 'int ElementRoot(',
                        'int ElementBullet(', 'void Committed(', 'void ResolveElementRune('))
    maps='\nstd::map<CBullet*,ElementRate>& BulletRates(){static std::map<CBullet*,ElementRate> m;return m;}\n'
    tests=r'''
int main(){int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::printf("FAIL line%d\n",__LINE__);return 1;}}while(0)
const int roots[]={2531,2537,2533},bullets[]={25311,2537,2533},special[]={-1,0,2,1},counters[]={25580,25582,25581};
for(int rank=0;rank<4;++rank)for(int rune=0;rune<4;++rune)for(int element=0;element<3;++element){
    CCharacter owner,target;CGameWorld::GetInstance().owner=&owner;ElementRates().clear();BulletRates().clear();
    auto& p=owner.book.set.data;p.rune=rune;p.level=rank;p.p.m_nX[0]=11000+rank*3000;
    CSpellInstance cast;cast.id=roots[element];
    for(int n=1;n<=4;++n){cast.serial=n;Committed(&owner,&cast);
        if(n<4){CHECK(owner.GetFirstAura(counters[element]));CHECK(owner.GetFirstAura(counters[element])->count==n);CHECK(ElementRates().empty());}
    }
    CHECK(!owner.GetFirstAura(counters[element]));const auto snapshot=ElementRates().at({7,4});
    int active=element==special[rune]?rune:0;CHECK(snapshot.rune==active);CHECK(snapshot.rank==rank);CHECK(snapshot.rate==11000+rank*3000);
    if(active==2){CHECK(owner.GetFirstAura(25525));CHECK(owner.GetFirstAura(25525)->value==10);}else CHECK(!owner.GetFirstAura(25525));
    CBullet bullet{bullets[element],-10,&target};BulletRates()[&bullet]=snapshot;
    p.rune=0; // Later rune changes cannot alter an existing field/bullet snapshot.
    ResolveElementRune(&bullet);
    if(active==1){CHECK(target.GetFirstAura(25521));CHECK(target.GetFirstAura(25521)->value==6+3*rank);}
    else if(active==3){CHECK(target.GetFirstAura(25533));CHECK(target.GetFirstAura(25533)->value==188);}
    else CHECK(target.auras.empty());
    target.auras.clear();bullet.hp=0;ResolveElementRune(&bullet);CHECK(target.auras.empty());
    bullet.hp=-10;target.dead=true;ResolveElementRune(&bullet);CHECK(target.auras.empty());
    target.dead=false;owner.mage=false;ResolveElementRune(&bullet);CHECK(target.auras.empty());
    owner.mage=true;bullet.id=999;ResolveElementRune(&bullet);CHECK(target.auras.empty());
}
std::printf("{\"success\":true,\"rune_checks\":%d,\"ws_verified\":false}\n",checks);return 0;}
'''
    if 'CommittedInstances()' in source:
        fixture=fixture.replace('#include <map>', '#include <map>\n#include <set>\nusing INT64=long long;enum {satInitialCostValue=0};')
        fixture=fixture.replace('int id=2531,serial=1;', 'int id=2531,serial=1;UINT32 from=7;int GetAttr(int){return 1;}void SetAttr(int,int){}UINT32 GetFromObjID(){return from;}')
        # Existing blink-cost code has a W3 shift-width warning unrelated to
        # the reset branch. Keep the extracted production body unchanged.
        actual+='\n#pragma warning(push)\n#pragma warning(disable:4334)\n'+extract(source,'void Prepare(')+'\n#pragma warning(pop)\n'
        tests=tests.replace('cast.serial=n;Committed(&owner,&cast);',
            'cast.serial=n;Prepare(&owner,&cast);Committed(&owner,&cast);Committed(&owner,&cast);')
        tests=tests.replace('BulletRates().clear();', 'BulletRates().clear();CommittedInstances().clear();')
        # Exercise the real Init-time reset again at the same address, with the
        # post-effect fallback deliberately invoking the same method twice.
    (HERE/'native-tests/element_runes.cpp').write_text(fixture+rates+maps+actual+tests,encoding='utf8')
    (HERE/'native-tests/element_runes-source.json').write_text(json.dumps(dict(module_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),scope='Actual Committed/ResolveElementRune, native fixture; not WS, timer scheduling or attribute rollback',ws_verified=False),indent=2),encoding='utf8')


if __name__=='__main__':main()
