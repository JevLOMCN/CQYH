
#include <map>
#include <cstdio>
#include <algorithm>
using INT32=int;using UINT32=unsigned;using INT64=long long;
#define CONVERT_TIME(x) ((x)*16/1000)
enum {otRole=0,otNpc=1,otMissile=2};
struct CSceneObject {int type;explicit CSceneObject(int t):type(t){}int GetObjType(){return type;}};
struct CSpellInstance {UINT32 from;int serial,id;UINT32 GetFromObjID(){return from;}int GetSpellSerial(){return serial;}int GetID(){return id;}};
struct CCharacter:CSceneObject {CSpellInstance* pending=nullptr;CCharacter():CSceneObject(otRole){}CSpellInstance* GetPendingSpell(){return pending;}};
struct CMissile:CSceneObject {CMissile():CSceneObject(otMissile){}};
struct CBullet {int id;int GetSpellID(){return id;}};
struct CGameWorld {UINT32 frame=0;static CGameWorld& GetInstance(){static CGameWorld world;return world;}UINT32 GetGameFrame(){return frame;}};

class FieldSpellScope {
    CSpellInstance* m_spell=nullptr;
public:
    FieldSpellScope()=default;
    FieldSpellScope(const FieldSpellScope&)=delete;
    FieldSpellScope& operator=(const FieldSpellScope&)=delete;
    ~FieldSpellScope();
    void Bind(CSpellInstance*,CSceneObject*);
};
void CaptureField(CMissile*,CSpellInstance*);
void ResetField(CMissile*);
void CaptureBullet(CBullet*,CSpellInstance*);
void CaptureBullet(CBullet*,CMissile*);
void ResetBullet(CBullet*);
struct ElementRate { int element,rate; UINT32 frame; int rune=0,rank=0; };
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
std::map<CSpellInstance*,ElementRate>& ScopedSpellRates()
{ static auto* rates=new std::map<CSpellInstance*,ElementRate>;return *rates; }
std::map<CMissile*,ElementRate>& FieldRates()
{ static auto* rates=new std::map<CMissile*,ElementRate>;return *rates; }
std::map<CBullet*,ElementRate>& BulletRates()
{ static auto* rates=new std::map<CBullet*,ElementRate>;return *rates; }
const ElementRate* ResolveSpellRate(CSpellInstance* spell)
{
    if(!spell)return nullptr;
    auto scoped=ScopedSpellRates().find(spell);
    if(scoped!=ScopedSpellRates().end())return &scoped->second;
    auto root=ElementRates().find({spell->GetFromObjID(),spell->GetSpellSerial()});
    if(root==ElementRates().end() || CGameWorld::GetInstance().GetGameFrame()-root->second.frame>=CONVERT_TIME(20000))return nullptr;
    return &root->second;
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

FieldSpellScope::~FieldSpellScope()
{
    if(m_spell)ScopedSpellRates().erase(m_spell);
}
void FieldSpellScope::Bind(CSpellInstance* spell,CSceneObject* source)
{
    if(m_spell)ScopedSpellRates().erase(m_spell);
    m_spell=nullptr;
    if(!spell || !source)return;
    if(source->GetObjType()==otMissile)
    {
        auto field=FieldRates().find(static_cast<CMissile*>(source));
        if(field==FieldRates().end())return;
        ScopedSpellRates()[spell]=field->second;m_spell=spell;
    }
    else if(source->GetObjType()==otRole || source->GetObjType()==otNpc)
    {
        CSpellInstance* parent=static_cast<CCharacter*>(source)->GetPendingSpell();
        auto scoped=ScopedSpellRates().find(parent);
        if(scoped==ScopedSpellRates().end())return;
        ScopedSpellRates()[spell]=scoped->second;m_spell=spell;
    }
}
void CaptureField(CMissile* field,CSpellInstance* spell)
{
    if(!field)return;
    FieldRates().erase(field);
    if(!spell || (ElementRoot(spell->GetID())<0 && ElementBullet(spell->GetID())<0))return;
    if(const ElementRate* rate=ResolveSpellRate(spell))FieldRates()[field]=*rate;
}
void ResetField(CMissile* field){FieldRates().erase(field);}
void CaptureBullet(CBullet* bullet,CSpellInstance* spell)
{
    if(!bullet || ElementBullet(bullet->GetSpellID())<0)return;
    if(const ElementRate* rate=ResolveSpellRate(spell))
        if(rate->element==ElementBullet(bullet->GetSpellID()))BulletRates()[bullet]=*rate;
}
void CaptureBullet(CBullet* bullet,CMissile* field)
{
    if(!bullet || ElementBullet(bullet->GetSpellID())<0)return;
    auto found=FieldRates().find(field);
    if(found!=FieldRates().end() && found->second.element==ElementBullet(bullet->GetSpellID()))
        BulletRates()[bullet]=found->second;
}
void ResetBullet(CBullet* bullet){BulletRates().erase(bullet);}

int main()
{
    int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::printf("FAIL line%d\n",__LINE__);return 1;}}while(0)
    CGameWorld::GetInstance().frame=100;
    CSpellInstance root1{1,10,2534},root2{2,10,2537},newRoot{1,11,2534};
    CSpellInstance child{700,11,25340},nested{1,11,25341},iceChild{701,10,2537};
    CCharacter owner;CMissile fire,ice;
    CBullet first{25340},second{25341},third{2537},wrong{2533},late{25340},reused{25310},directWall{2534};
    ElementRates()[{1,10}]={0,14000,100,1,3};ElementRates()[{2,10}]={1,17000,100};
    CaptureField(&fire,&root1);CaptureField(&ice,&root2);
    CHECK(FieldRates().at(&fire).rate==14000);CHECK(FieldRates().at(&ice).rate==17000);
    CaptureBullet(&directWall,&fire);CHECK(BulletRates().at(&directWall).rate==14000);
    ElementRates()[{1,11}]={0,20000,100};
    {
        FieldSpellScope scope;scope.Bind(&child,&fire);
        CHECK(ScopedSpellRates().at(&child).rate==14000);
        CaptureBullet(&first,&child);CHECK(BulletRates().at(&first).rate==14000);
        owner.pending=&child;
        {
            FieldSpellScope nestedScope;nestedScope.Bind(&nested,&owner);
            CaptureBullet(&second,&nested);CHECK(BulletRates().at(&second).rate==14000);
        }
        CHECK(ScopedSpellRates().find(&nested)==ScopedSpellRates().end());
        scope.Bind(&child,&ice);CaptureBullet(&third,&ice);
        CHECK(ScopedSpellRates().at(&child).element==1);CHECK(BulletRates().at(&third).rate==17000);
        CaptureBullet(&wrong,&fire);CHECK(BulletRates().find(&wrong)==BulletRates().end());
    }
    CHECK(ScopedSpellRates().empty());CHECK(BulletRates().at(&first).rate==14000);
    CGameWorld::GetInstance().frame=1000;
    CHECK(ResolveSpellRate(&root1)==nullptr);
    {
        FieldSpellScope scope;scope.Bind(&child,&fire);CaptureBullet(&late,&child);
        CHECK(BulletRates().at(&late).rate==14000);CHECK(BulletRates().at(&late).rune==1);CHECK(BulletRates().at(&late).rank==3);
    }
    ResetField(&fire);CHECK(FieldRates().find(&fire)==FieldRates().end());
    {
        FieldSpellScope scope;scope.Bind(&child,&fire);CHECK(ScopedSpellRates().empty());
    }
    ElementRates()[{1,11}]={0,20000,1000};CaptureField(&fire,&newRoot);
    CHECK(FieldRates().at(&fire).rate==20000);CHECK(BulletRates().at(&first).rate==14000);
    CaptureBullet(&reused,&newRoot);CHECK(BulletRates().at(&reused).rate==20000);
    ResetBullet(&reused);CHECK(BulletRates().find(&reused)==BulletRates().end());
    ResetField(&fire);ResetField(&ice);
    for(CBullet* b:{&first,&second,&third,&wrong,&late,&reused,&directWall})ResetBullet(b);
    CHECK(FieldRates().empty());CHECK(ScopedSpellRates().empty());CHECK(BulletRates().empty());
    std::printf("{\"success\":true,\"lifecycle_checks\":%d,\"kind\":\"isolated actual map methods\",\"ws_verified\":false}\n",checks);
    return 0;
}
