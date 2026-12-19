from pathlib import Path
ROOT=Path(__file__).resolve().parent
SRC=Path('D:/1.05/1.05CQYH/CQYH/Server/NewServer/src/gameworld/object')
def function(text,name):
    start=text.index(name);body=text.index('{',start);depth=1;at=body+1
    while depth:
        depth+=(text[at]=='{')-(text[at]=='}');at+=1
    return text[start:at]
war=(SRC/'warrior_skills.cpp').read_text('utf-8-sig');spear=(SRC/'spear_skills.cpp').read_text('utf-8-sig')
common=r'''
#include <map>
#include <cassert>
#include <cstdio>
#include <vector>
using INT32=int;using INT64=long long;using UINT32=unsigned;using BOOL=int;
constexpr int TRUE=1,clsWarrior=0,clsSpear=5,otRole=0,qssPassiveBegin=1,qssPassiveEnd=7;
constexpr int catPHitCountDown=1,catPHitNum=2,catMaxMp=3,satModifierCostValue=1,satModifierCostValuePct=2,satSwitchSpell=3,satInitialCostValue=4,satInitialCostValuePct=5,RATE_MAX=10000;
int CONVERT_TIME(int x){return x;}
struct CSpell{int id=0,cost=0,pct=0;int GetAttr(int){return 0;}int GetID(){return id;}int GetLevel(){return 1;}int GetConsumeAttr(int n){return n==satModifierCostValue?cost:n==satModifierCostValuePct?pct:0;}void* GetExParam(){return nullptr;}};
struct CSpellSet{CSpell spell{};int level=1,slot=2;int GetLevel(){return level;}int GetRuneSlot(){return 0;}int GetEquipSlot(){return slot;}CSpell* GetSpell(){return &spell;}};
struct Book{std::map<int,CSpellSet> sets;CSpellSet* GetSpellSet(int id){auto i=sets.find(id);return i==sets.end()?nullptr:&i->second;}};
struct CAura{int id=0;};
struct CAuraInstance{int id=0,spell=0,marker=0;bool pending=false,removed=false;bool NeedRemove(){return pending||removed;}BOOL GetExtraData(int,int& x){x=marker;return 1;}void SetExtraData(int,int n){marker=n;}int GetSpellID(){return spell;}};
struct CSpellConfig{static CSpellConfig& GetInstance(){static CSpellConfig x;return x;}CSpell* FindSpellTemplate(int,int,int){return nullptr;}CAura* FindAuraTemplate(int id){static CAura a;a.id=id;return &a;}};
struct CCharacter{int cls=0,mp=100,maximum=100,countdown=3,count=0,created=0;bool smart=false,multiple=false;Book book;std::map<int,CAuraInstance> auras;
 int GetObjType(){return otRole;}int GetClass(){return cls;}Book& GetSpellBook(){return book;}int GetAttr(int n){return n==catPHitCountDown?countdown:n==catPHitNum?count:maximum;}int GetMp(){return mp;}
 unsigned GetObjID(){return 123;}CAuraInstance* GetFirstAura(int id){auto i=auras.find(id);return i==auras.end()||i->second.removed?nullptr:&i->second;}
 void RemoveAura(CAuraInstance* a,BOOL){a->removed=true;}CAuraInstance* AppendAura(CAura* a,CCharacter*,unsigned,void*,int,int,int spell,int){++created;auto& x=auras[a->id];x={a->id,spell};return &x;}
 void Learn(int id){book.sets[id].spell.id=id;}void Buff(int id,int spell=0){auras[id]={id,spell};}
};using CRole=CCharacter;
namespace cqyh {namespace warrior {
CSpell* Learned(CCharacter* o,int id){if(!o||o->cls!=clsWarrior)return nullptr;auto* x=o->book.GetSpellSet(id);return x&&x->GetLevel()>=0?x->GetSpell():nullptr;}
bool SmartHalfMoon(CCharacter* o){return o->smart;}bool MultipleHalfMoonEnemies(CCharacter* o){return o->multiple;}
'''
common+=function(war,'bool SwordAttack(')+'\n'+function(war,'static void SyncHalfMoon(')+'\n'+function(war,'CSpell* SelectAttack(')+r'''
}namespace spear {
CSpell* Learned(CCharacter* o,int id){if(!o||o->cls!=clsSpear)return nullptr;auto* x=o->book.GetSpellSet(id);return x&&x->GetLevel()>=0?x->GetSpell():nullptr;}
bool SmartSweep(CCharacter* o){return o->smart;}bool MultipleSweepEnemies(CCharacter* o){return o->multiple;}
CAuraInstance* Add(CCharacter* target,CCharacter* owner,CSpell* skill,int id,int ms,int stacks=0){CAura a{id};return target->AppendAura(&a,owner,owner->GetObjID(),nullptr,ms,stacks,skill->GetID(),1);}
'''+function(spear,'CSpell* SelectAttack(')+r'''
}}
unsigned checks=0;void Check(bool x){++checks;if(!x){printf("FAIL check %u\n",checks);std::abort();}}
const int children[]={1431,1432,1433,1434,1435,1436,1437,1450,1451};
const int parents[]={1033,1034,1036,1038,1042,1043,1049,1050,1051};
const int buffs[]={10330,10340,10360,10380,10420,10430,10490,10500,10510};
CCharacter Warrior(){CCharacter o;o.Learn(1030);o.Learn(1032);o.Learn(1430);for(int i=0;i<9;++i){o.Learn(children[i]);o.Learn(parents[i]);}return o;}
CCharacter Spear(){CCharacter o;o.cls=clsSpear;for(int id:{1200,1203,1208,1210,1215,1600,1601,1602,1603,1604,1607})o.Learn(id);return o;}
int main(){
 for(int mask=0;mask<512;++mask)for(bool power:{false,true}){
  for(int which=0;which<10;++which){auto o=Warrior();o.count=power?2:0;for(int i=0;i<9;++i)if(mask&(1<<i))o.Buff(buffs[i]);
   const int id=which<9?children[which]:1430;const bool valid=which<9?(mask&(1<<which))!=0:power;
   auto* chosen=cqyh::warrior::SelectAttack(&o,o.book.GetSpellSet(id)->GetSpell());Check(chosen);Check((chosen->id==id)==valid);Check(o.mp==100&&o.count==(power?2:0)&&o.created==0);
  }
 }
 {auto o=Warrior();o.Buff(10340);o.mp=1;o.book.sets[1432].spell.cost=2;Check(cqyh::warrior::SelectAttack(&o,&o.book.sets[1432].spell)->id==1030);Check(o.mp==1);}
 {auto o=Warrior();o.Buff(10360);o.auras[10360].pending=true;Check(cqyh::warrior::SelectAttack(&o,&o.book.sets[1433].spell)->id==1030);}
 {auto o=Warrior();o.Buff(10340);o.smart=true;o.multiple=false;Check(cqyh::warrior::SelectAttack(&o,&o.book.sets[1432].spell)->id==1432);Check(!o.auras[10340].removed);}
 {auto o=Warrior();o.smart=true;o.multiple=true;o.Buff(10330);
  auto choose=[&](int id){return cqyh::warrior::SelectAttack(&o,&o.book.sets[id].spell)->id;};
  Check(choose(1431)==1432);Check(choose(1432)==1432);Check(o.created==1);
  o.Buff(10360);Check(choose(1433)==1433);o.auras[10360].pending=true;Check(choose(1433)==1432);
  o.multiple=false;Check(choose(1432)==1431);Check(o.auras[10340].removed);
  o.multiple=true;o.mp=1;o.book.sets[1432].spell.cost=2;Check(choose(1431)==1431);
  o.smart=false;Check(choose(1432)==1431);Check(o.auras[10340].removed);}
 {auto o=Warrior();o.book.sets[1032].slot=0;o.count=2;Check(cqyh::warrior::SelectAttack(&o,&o.book.sets[1430].spell)->id==1030);}
 {auto o=Warrior();o.book.sets[1032].level=-1;o.count=2;Check(cqyh::warrior::SelectAttack(&o,&o.book.sets[1430].spell)->id==1030);}
 {auto o=Warrior();o.smart=true;o.multiple=true;Check(cqyh::warrior::SelectAttack(&o,&o.book.sets[1030].spell)->id==1432);Check(o.created==1);}
 for(int mask=0;mask<32;++mask)for(int origin:{1208,1215})for(int id:{1600,1601,1602,1603,1604,1607}){
  auto o=Spear();if(mask&1)o.Buff(12030);if(mask&2)o.Buff(12031);if(mask&4)o.Buff(12080,origin);if(mask&8)o.Buff(12100);if(mask&16)o.Buff(12101);
  const bool valid=id==1600?(mask&1)&&!(mask&2):id==1601?(mask&1)&&(mask&2):id==1602?(mask&4)&&origin==1208:id==1607?(mask&4)&&origin==1215:id==1603?(mask&8):bool(mask&16);
  auto* chosen=cqyh::spear::SelectAttack(&o,&o.book.sets[id].spell);Check(chosen);Check((chosen->id==id)==valid);Check(o.created==0&&o.mp==100);
 }
 {auto o=Spear();o.Buff(12030);o.Buff(12031);o.smart=true;o.multiple=false;Check(cqyh::spear::SelectAttack(&o,&o.book.sets[1601].spell)->id==1200);}
 {auto o=Spear();o.Buff(12030);o.Buff(12031);o.auras[12030].marker=0x535750;Check(cqyh::spear::SelectAttack(&o,&o.book.sets[1601].spell)->id==1200);Check(o.auras[12030].removed&&o.auras[12031].removed);}
 {auto o=Spear();o.Buff(12080,1208);o.auras[12080].pending=true;Check(cqyh::spear::SelectAttack(&o,&o.book.sets[1602].spell)->id==1200);}
 printf("PASS %u actual selector multi-buff, stale phase, counter/resource and no-consumption checks\n",checks);
}
'''
(ROOT/'selector-checks.cpp').write_text(common,'utf-8')
print('Prepared actual production SelectAttack functions; mock engine boundaries only')
