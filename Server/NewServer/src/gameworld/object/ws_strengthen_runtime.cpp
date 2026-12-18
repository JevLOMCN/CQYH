#include "stdafx.h"
#include "ws_strengthen_effects.h"
#include "ws_strengthen_runtime.h"
#include "role.h"
#include "item_bag.h"
#include "trade.h"
#include "message_handler.h"
#include "spell_set.h"
#include "spell_book.h"
#include "spell_config.h"
#include "spell.h"
#include <algorithm>
#include <cstring>
#include <map>
namespace cqyh::strengthen {
namespace {
std::map<CRole*,std::array<int,2>> inactive;
constexpr int duplicate=1373,unknown=1374,invalid=1375,limit=1376,maximum=1377,closed=1378;
thread_local CRole* paying=nullptr;
thread_local int payingSpell=0,spent=0;
thread_local Change cost{};
}
int Stored(CRole* r,const Skill& s){
 auto it=inactive.find(r);return it==inactive.end()?0:it->second[s.slot-1];
}
void Store(CRole* r,const Skill& s,int level){
 if(!r||r->GetClass()!=s.job||level<0||level>3)return;
 auto& pair=inactive[r];pair[s.slot-1]=level;
 if(!pair[0]&&!pair[1])inactive.erase(r);
}
void Forget(CRole* r){inactive.erase(r);Reset(r);}
namespace {
Slot Read(CRole* r,const Skill& s){
 auto* set=r->GetSpellBook().GetSpellSet(s.spell);
 if(set&&set->GetActualLevel()>=0)return {std::clamp(int(set->GetActualLevel()),1,3),true};
 return {Stored(r,s),false};
}
bool Ready(CRole* r){return r&&!r->IsLoading()&&!r->IsDead()&&r->GetLevel()>=40&&r->GetMoveState()!=CMS_STALL&&!r->GetTrade()->IsTrading();}
void Put(unsigned char* p,int at,int val,int bytes=2){for(int i=0;i<bytes;i++)p[at+i]=static_cast<unsigned char>(val>>(8*i));}
void Row(unsigned char* p,const Skill& s,Slot st){Put(p,0,s.slot);Put(p,2,st.level);Put(p,4,st.active?1:0);}
void Send(CRole* r,int op,unsigned char* p,int bytes){
 Put(p,0,op);
 CCliMessageHandler::GetInstance().DoWsAppearance(r,op,reinterpret_cast<const char*>(p),bytes,FALSE);
}
void One(CRole* r,const Skill& s){unsigned char packet[8]={};Row(packet+2,s,Read(r,s));Send(r,434,packet,8);}
}
bool Paid(CRole* r,int id){return paying==r&&payingSpell==id;}
// Called from AdvanceSpellRank after its level and template checks, before any effects.
bool Commit(CRole* r,int id){
 if(!Paid(r,id))return false;
 payingSpell=0;
 spent=r->GetItemBag()->WsWushuangSpend(cost.book,cost.quantity,cost.stone,cost.stones);
 return spent==errSuccess;
}
void Sync(CRole* r){
 if(!r)return;
 unsigned char packet[20]={};int count=0;
 for(const auto& s:skills)if(s.job==r->GetClass()){
  const auto st=Read(r,s);if(st.level)Row(packet+8+6*count++,s,st);
 }
 Put(packet,2,8+6*count);Put(packet,4,count,4);
 Send(r,435,packet,8+6*count);
}
int Learn(CRole* r,int book,int spell){
 const auto* s=ByBook(book);
 if(!r||!s||s->spell!=spell)return invalid;
 if(s->job!=r->GetClass())return errSpellLearningClassError;
 if(r->GetLevel()<40)return errSpellLearningLevelError;
 if(!Ready(r))return closed;
 const auto x=Plan(s,r->GetClass(),r->GetLevel(),Read(r,*s),Action::Learn,0,2);
 if(x.result==Result::AlreadyKnown)return duplicate;
 if(x.result!=Result::Ok||!CSpellConfig::GetInstance().FindSpellTemplate(spell,1,0))return invalid;
 Store(r,*s,x.next.level); // The panel requests a snapshot on each open.
 return errSuccess;
}
int Handle(CRole* r,const unsigned char* p,unsigned size){
 if(!Ready(r))return closed;
 if(!p||size!=6||paying)return invalid;
 unsigned short op;int index;
 std::memcpy(&op,p,2);std::memcpy(&index,p+2,4);
 if((op!=371&&op!=373)||index<1||index>2)return invalid;
 const Skill* s=nullptr;int active=0;
 for(const auto& row:skills)if(row.job==r->GetClass()){
  if(row.slot==index)s=&row;
  else if(Read(r,row).active)++active;
 }
 if(!s)return invalid;
 const Slot st=Read(r,*s);
 const auto act=op==371?Action::Upgrade:(st.active?Action::Disable:Action::Activate);
 const Change x=Plan(s,r->GetClass(),r->GetLevel(),st,act,active,2);
 switch(x.result){
 case Result::Unknown:return unknown;case Result::Maximum:return maximum;case Result::Limit:return limit;
 case Result::Ok:break;default:return invalid;
 }
 auto& cfg=CSpellConfig::GetInstance();
 if(!cfg.FindSpellTemplate(s->spell,x.next.level,0))return invalid;
 if(act==Action::Activate){
  int result=r->LearnSpell(s->spell,st.level,TRUE);if(result!=errSuccess)return invalid;
  Store(r,*s,0);
 }else if(act==Action::Disable){
  if(!r->RemoveSpell(s->spell))return invalid;
  Reset(r,s->spell);Store(r,*s,st.level);
 }else{
  auto* set=r->GetSpellBook().GetSpellSet(s->spell);
  if(st.active&&(!set||set->GetActualLevel()!=st.level||set->GetRuneSlot()!=0))return invalid;
  if(!st.active){
   const int rc=r->GetItemBag()->WsWushuangSpend(x.book,x.quantity,x.stone,x.stones);
   if(rc!=errSuccess)return rc==errItemNotEnough?1579:invalid;
   Store(r,*s,x.next.level);
  }else{
   paying=r;payingSpell=s->spell;cost=x;spent=0;
   const BOOL ok=r->AdvanceSpellRank(s->spell,0);
   paying=nullptr;payingSpell=0;
   if(!ok||spent!=errSuccess||set->GetActualLevel()!=x.next.level)return spent==errItemNotEnough?1579:invalid;
  }
 }
 One(r,*s);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
 return errSuccess;
}
}
