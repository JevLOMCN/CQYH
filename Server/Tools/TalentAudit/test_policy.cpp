#include "candidate/ws_talent_policy.h"
#include <cassert>
#include <iostream>
using namespace cqyh::talent;
int main(){
 State s;int charges=0;auto spend=[&](int item,int count){assert(item>0&&count>0);++charges;return true;};auto deny=[](int,int){return false;};
 assert(s.Inject(-1,60,0,spend)==Result::InvalidSlot);assert(s.Inject(6,60,0,spend)==Result::InvalidSlot);assert(s.Inject(0,60,0,spend)==Result::Locked);assert(!charges);
 assert(s.Activate(2041,29)==Result::RoleLevel);assert(s.Activate(2041,30)==Result::Ok);assert(s.Activate(2041,30)==Result::AlreadyActive);
 assert(s.Upgrade(0,30,spend)==Result::NeedExperience);assert(s.Inject(0,30,0,deny)==Result::NeedMaterial);assert(!charges&&s.Get(0).experience==0);
 assert(s.Select(0,30,6,0)==Result::SealLevel);assert(s.Select(0,30,6,256)==Result::InvalidSeal);assert(s.Select(0,30,7,0)==Result::InvalidClass);
 int counts[9]{};for(int roll=0;roll<10000;++roll){State x;assert(x.Activate(2041,30)==Result::Ok);assert(x.Inject(0,30,roll,spend)==Result::Ok);++counts[x.Get(0).experience];}assert(counts[8]==1000&&counts[6]==2700&&counts[4]==3780&&counts[2]==2520);
 for(int slot=0;slot<6;++slot){if(slot)assert(s.Activate(2041+slot,60)==Result::Ok);for(int level=1;level<30;++level){assert(s.Get(slot).level==level);while(s.Get(slot).experience<Costs[slot][level].experience)assert(s.Inject(slot,60,0,spend)==Result::Ok);int before=charges;assert(s.Inject(slot,60,0,spend)==Result::Full);assert(charges==before);if(Costs[slot][level].breakItem){assert(s.Upgrade(slot,60,deny)==Result::NeedMaterial);assert(s.Get(slot).level==level);}assert(s.Upgrade(slot,60,spend)==Result::Ok);assert(s.Get(slot).experience==0);if(level+1==10||level+1==20||level+1==30){int seal=(level+1)/10-1;assert(s.Select(slot,60,6,seal)==Result::Ok);assert(s.Get(slot).seal==seal);}}
  int before=charges;assert(s.Inject(slot,60,0,spend)==Result::Full);assert(s.Upgrade(slot,60,spend)==Result::Full);assert(before==charges);assert(s.Select(slot,60,6,0)==Result::Ok);assert(s.Select(slot,60,6,2)==Result::Ok);
 }
 std::array<int,128> mage{},sorcerer{};s.Attributes(1,60,[&](int attr,int n){mage.at(attr)+=n;});s.Attributes(6,60,[&](int attr,int n){sorcerer.at(attr)+=n;});assert(mage==sorcerer);assert(mage[16]==50&&mage[17]==240&&mage[3]==60&&mage[5]==60&&mage[9]==30);assert(mage[2]==0&&mage[4]==0&&mage[8]==0);
 assert(s.Power(6,60)==s.Power(1,60));auto saved=s.Save();assert(saved.size()==84);State restored;assert(restored.Load(saved.data(),unsigned(saved.size())));assert(restored.Save()==saved);assert(restored.Snapshot(42).size()==82);assert(restored.Acknowledge(5).size()==18);assert(restored.Acknowledge(6).empty());
 auto old=restored.Save();saved[20]^=1;assert(!restored.Load(saved.data(),unsigned(saved.size())));assert(restored.Save()==old);assert(!restored.Load(old.data(),83));assert(!restored.Load(nullptr,84));assert(restored.Save()==old);
 for(int cls=0;cls<7;++cls){std::array<int,128> attrs{};s.Attributes(cls,60,[&](int at,int n){attrs.at(at)+=n;});assert(s.Power(cls,60)>0);}
 std::cout<<"PASS talent policy: six slots/seven classes, injection distribution, all174 upgrades, no-charge boundaries, mage=sorcerer, min/max attributes, versioned persistence, WS82/18-byte snapshots\n";
}
