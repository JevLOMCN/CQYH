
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
struct ElementRate { int element,rate; UINT32 frame; };
using CastKey=std::pair<UINT32,INT32>;
std::map<CastKey,ElementRate>& ElementRates()
{ static auto* rates=new std::map<CastKey,ElementRate>;return *rates; }

bool OrdinaryElementRoute(int rune,int element)
{
    // Reference all-rune routers retain ordinary effects on the other two elements.
    // The selected element's special effect is still pending; never fake it as base.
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
void Committed(CCharacter* owner,CSpellInstance* spell)
{
    const UINT32 now=CGameWorld::GetInstance().GetGameFrame();
    auto& rates=ElementRates();
    for(auto it=rates.begin();it!=rates.end();)
        if(now-it->second.frame>=CONVERT_TIME(20000))it=rates.erase(it);else ++it;
    if(!Mage(owner) || !spell)return;
    const int element=ElementRoot(spell->GetID());if(element<0)return;
    CSpellSet* set=owner->GetSpellBook().GetSpellSet(2558);
    if(!set || set->GetLevel()<0 || set->GetEquipSlot()<qssPassiveBegin || set->GetEquipSlot()>=qssPassiveEnd)return;
    CSpell* passive=set->GetSpell();
    if(!passive || passive->GetRuneSlot()<0 || passive->GetRuneSlot()>3)return;
    const bool ordinary=OrdinaryElementRoute(passive->GetRuneSlot(),element);
    const int counters[]={25580,25582,25581};
    const int visuals[][3]={{25583,25584,25585},{25586,25587,25588},{25589,25510,25511}};
    for(int id:counters)if(!CSpellConfig::GetInstance().FindAuraTemplate(id))return;
    for(const auto& group:visuals)for(int id:group)if(!CSpellConfig::GetInstance().FindAuraTemplate(id))return;
    int count=0;
    if(CAuraInstance* old=owner->GetFirstAura(counters[element]))count=old->GetStackCount();
    for(int id:counters)while(CAuraInstance* old=owner->GetFirstAura(id))owner->RemoveAura(old,TRUE);
    for(const auto& group:visuals)for(int id:group)
        while(CAuraInstance* old=owner->GetFirstAura(id))owner->RemoveAura(old,TRUE);
    // Switching to an unresolved special route still clears ordinary counters.
    // Otherwise returning to the previous element could consume a stale third layer.
    if(!ordinary)return;
    ExtraParam params={};
    if(count>=3)
    {
        rates[{owner->GetObjID(),spell->GetSpellSerial()}]={element,std::clamp(passive->GetExParam()->m_nX[0],10000,100000),now};
        return;
    }
    ++count;
    State(owner,counters[element],params,20000,passive->GetLevel(),count,2558);
    State(owner,visuals[element][count-1],params,20000,passive->GetLevel(),1,2558);
}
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
