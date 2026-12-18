
#include <map>
#include <set>
using INT64=long long;enum {satInitialCostValue=0};
#include <algorithm>
#include <cstdio>
using UINT32=unsigned;using INT32=int;
#define CONVERT_TIME(x) ((x)*16/1000)
#define TRUE 1
enum {qssPassiveBegin=10,qssPassiveEnd=20};
struct ExtraParam {int m_nX[4]={};};
struct CAuraInstance {int id,count;int value=0;int GetStackCount(){return count;}};
struct CSpell {int rune=0,level=0;ExtraParam p;int GetRuneSlot(){return rune;}int GetLevel(){return level;}ExtraParam* GetExParam(){return &p;}};
struct CSpellSet {CSpell data;int slot=-1;int GetLevel(){return data.level;}int GetEquipSlot(){return slot;}CSpell* GetSpell(){return &data;}};
struct Book {CSpellSet set;bool learned=true;CSpellSet* GetSpellSet(int){return learned?&set:nullptr;}};
struct CCharacter {Book book;std::map<int,CAuraInstance> auras;bool mage=true;bool dead=false;bool IsDead(){return dead;}Book& GetSpellBook(){return book;}UINT32 GetObjID(){return 7;}CAuraInstance* GetFirstAura(int id){auto i=auras.find(id);return i==auras.end()?nullptr:&i->second;}void RemoveAura(CAuraInstance* a,int){auras.erase(a->id);}bool AppendAura(void* data,CCharacter*,UINT32,ExtraParam* p,int,int,int,int){int id=(int)(size_t)data;auras[id]={id,1,p->m_nX[0]};return true;}};
struct CSpellInstance {int id=2531,serial=1;UINT32 from=7;int GetAttr(int){return 1;}void SetAttr(int,int){}UINT32 GetFromObjID(){return from;}int GetID(){return id;}int GetSpellSerial(){return serial;}};
struct CSpellConfig {static CSpellConfig& GetInstance(){static CSpellConfig c;return c;}void* FindAuraTemplate(int id){return (void*)(size_t)id;}};
struct CGameWorld {static CGameWorld& GetInstance(){static CGameWorld w;return w;}CCharacter* owner=nullptr;CCharacter* FindValidCharacter(UINT32){return owner;}UINT32 GetGameFrame(){return 100;}};
bool Mage(CCharacter* c){return c&&c->mage;}
bool State(CCharacter* c,int id,ExtraParam p,int,int,int count=1,int=0){c->auras[id]={id,count,p.m_nX[0]};return true;}

using CAura=void;
struct CBullet {int id,hp=-10;CCharacter* target;int GetSpellID(){return id;}int GetTargetHpChangeValue(){return hp;}UINT32 GetCasterID(){return 7;}CCharacter* GetTarget(){return target;}};
struct ElementRate { int element,rate; UINT32 frame; int rune=0,rank=0; };
using CastKey=std::pair<UINT32,INT32>;
std::set<CSpellInstance*>& CommittedInstances()
{ static auto* seen=new std::set<CSpellInstance*>;return *seen; }
std::map<CastKey,ElementRate>& ElementRates()
{ static auto* rates=new std::map<CastKey,ElementRate>;return *rates; }


std::map<CBullet*,ElementRate>& BulletRates(){static std::map<CBullet*,ElementRate> m;return m;}
bool OrdinaryElementRoute(int rune,int element)
{
    // Reference all-rune routers retain ordinary effects on the other two elements.
    // Selected elements use rune snapshots; other elements retain the ordinary route.
    if(rune<0 || rune>3 || element<0 || element>2)return false;
    const int special[]={-1,0,2,1};
    return element!=special[rune];
}
int ElementRoot(int id)
{
    switch(id)
    {
    case 2531:case 2534:case 2539:case 2540:case 2544:case 2545:case 2549:return 0;
    case 2537:case 2550:return 1;
    case 2533:case 2536:case 2546:return 2;
    default:return -1;
    }
}
int ElementBullet(int id)
{
    switch(id)
    {
    case 2534:case 25311:case 25312:case 25340:case 2539:case 2540:case 2544:case 2545:
    case 25492:case 25491:case 25490:case 2549:
    case 25310:case 25313:case 25341:case 25342:return 0;
    case 2537:case 2550:case 25502:case 25504:return 1;
    case 2533:case 2536:case 25360:case 2546:case 25333:case 25335:case 25338:case 25339:return 2;
    default:return -1;
    }
}
void Committed(CCharacter* owner,CSpellInstance* spell)
{
    // Native ExCast can precede DoEffect (Ice563ms < prepare625ms).
    // Publish before the first real effect; DoEffect remains a fallback.
    if(!Mage(owner) || !spell || spell->GetFromObjID()!=owner->GetObjID() || ElementRoot(spell->GetID())<0)return;
    if(!CommittedInstances().insert(spell).second)return;
    const UINT32 now=CGameWorld::GetInstance().GetGameFrame();
    auto& rates=ElementRates();
    for(auto it=rates.begin();it!=rates.end();)
        if(now-it->second.frame>=CONVERT_TIME(20000))it=rates.erase(it);else ++it;
    if(!Mage(owner) || !spell)return;
    const int element=ElementRoot(spell->GetID());if(element<0)return;
    CSpellSet* set=owner->GetSpellBook().GetSpellSet(2558);
    // Learned passive: normal WS has no passive-slot equip request.
    if(!set || set->GetLevel()<0)return;
    CSpell* passive=set->GetSpell();
    if(!passive || passive->GetRuneSlot()<0 || passive->GetRuneSlot()>3)return;
    const bool ordinary=OrdinaryElementRoute(passive->GetRuneSlot(),element);
    const int activeRune=ordinary?0:passive->GetRuneSlot();
    const int counters[]={25580,25582,25581};
    const int visuals[][3]={{25583,25584,25585},{25586,25587,25588},{25589,25510,25511},
                            {25512,25513,25514},{25515,25516,25517},{25518,25519,25520}};
    const int visualGroup=ordinary?element:element+3;
    for(int id:counters)if(!CSpellConfig::GetInstance().FindAuraTemplate(id))return;
    for(const auto& group:visuals)for(int id:group)if(!CSpellConfig::GetInstance().FindAuraTemplate(id))return;
    int count=0;
    if(CAuraInstance* old=owner->GetFirstAura(counters[element]))count=old->GetStackCount();
    for(int id:counters)while(CAuraInstance* old=owner->GetFirstAura(id))owner->RemoveAura(old,TRUE);
    for(const auto& group:visuals)for(int id:group)
        while(CAuraInstance* old=owner->GetFirstAura(id))owner->RemoveAura(old,TRUE);

    ExtraParam params={};
    if(count>=3)
    {
        rates[{owner->GetObjID(),spell->GetSpellSerial()}]={element,std::clamp(passive->GetExParam()->m_nX[0],10000,100000),now,activeRune,passive->GetLevel()};
        if(activeRune==2)
        {
            ExtraParam boost={};boost.m_nX[0]=10;
            // Snapshot native Char1 adds max-magic, with ordinary expiry rollback.
            State(owner,25525,boost,10000,passive->GetLevel(),1,2558);
        }
        return;
    }
    ++count;
    State(owner,counters[element],params,20000,passive->GetLevel(),count,2558);
    State(owner,visuals[visualGroup][count-1],params,20000,passive->GetLevel(),1,2558);
}
void ResolveElementRune(CBullet* bullet)
{
    if(!bullet || bullet->GetTargetHpChangeValue()>=0)return;
    auto found=BulletRates().find(bullet);
    if(found==BulletRates().end())return;
    const auto rate=found->second;
    if(rate.rune!=1 && rate.rune!=3)return;
    if(ElementBullet(bullet->GetSpellID())!=rate.element)return;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();
    if(!Mage(owner) || !target || target->IsDead())return;
    const int id=rate.rune==1?25521:25533;
    ExtraParam params={};
    // Fire reference rank base6/9/12/15; client schedule first2s, then2s,10s.
    // Ice slow magnitude3nativeframes is a disclosed reconstruction (188ms).
    params.m_nX[0]=rate.rune==1?6+3*std::clamp(rate.rank,0,3):188;
    if(CAura* aura=CSpellConfig::GetInstance().FindAuraTemplate(id))
        target->AppendAura(aura,owner,owner->GetObjID(),&params,
                           CONVERT_TIME(rate.rune==1?10000:1500),1,2558,rate.rank);
}
#pragma warning(push)
#pragma warning(disable:4334)
void Prepare(CCharacter* owner,CSpellInstance* spell)
{
    // Init is also the pool/stack-address reuse boundary for every class.
    if(spell)CommittedInstances().erase(spell);
    if(!Mage(owner) || !spell || spell->GetID()!=2554)return;
    CAuraInstance* overload=owner->GetFirstAura(25540);
    const int count=overload?std::clamp(overload->GetStackCount(),0,5):0;
    const INT64 value=static_cast<INT64>(spell->GetAttr(satInitialCostValue))*(1<<count);
    spell->SetAttr(satInitialCostValue,static_cast<INT32>(std::clamp<INT64>(value,0,0x7fffffff)));
}
#pragma warning(pop)

int main(){int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::printf("FAIL line%d\n",__LINE__);return 1;}}while(0)
const int roots[]={2531,2537,2533},bullets[]={25311,2537,2533},special[]={-1,0,2,1},counters[]={25580,25582,25581};
for(int rank=0;rank<4;++rank)for(int rune=0;rune<4;++rune)for(int element=0;element<3;++element){
    CCharacter owner,target;CGameWorld::GetInstance().owner=&owner;ElementRates().clear();BulletRates().clear();CommittedInstances().clear();
    auto& p=owner.book.set.data;p.rune=rune;p.level=rank;p.p.m_nX[0]=11000+rank*3000;
    CSpellInstance cast;cast.id=roots[element];
    for(int n=1;n<=4;++n){cast.serial=n;Prepare(&owner,&cast);Committed(&owner,&cast);Committed(&owner,&cast);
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
