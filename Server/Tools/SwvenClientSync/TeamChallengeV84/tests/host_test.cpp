#include "../source/ws_team_pve.cpp"
#include <cassert>
#include <iostream>
using namespace cqyh::team_pve;
int main(){
 auto& w=CGameWorld::GetInstance();CScene city;city.map=147;CScene dungeon;
 while((Day()+4)%7!=1)w.time+=86400;
 CRole a,b;a.id=1;b.id=2;a.scene=b.scene=&city;w.roles={{1,&a},{2,&b}};
 CNpc keeper;keeper.data.nTemplateID=4808;keeper.scene=&city;
 std::string storage;assert(InteractionText(&a,&keeper,storage));int result=99;
 auto select=[&](CRole& r,int id){assert(SelectOption(&r,&keeper,id,result));assert(!result);};
 w.time+=86400;select(a,84001);assert(!w.jumps);w.time-=86400;
 w.party.members={{1}};select(a,84001);assert(!w.jumps&&!a.GetVariable(Milestone));
 w.party.members={{1},{2}};b.level=19;select(a,84001);assert(!w.jumps);b.level=30;
 b.near=false;select(a,84001);assert(!w.jumps);b.near=true;
 b.trade.trading=true;select(a,84001);assert(!w.jumps);b.trade.trading=false;
 select(b,84001);assert(!w.jumps);
 select(a,84001);assert(w.jumps==1);a.scene=&dungeon;RoleEntered(&a,&dungeon);assert(w.jumps==2);b.scene=&dungeon;RoleEntered(&b,&dungeon);
 assert(a.GetVariable(JoinVar)==1&&b.GetVariable(JoinVar)==1);
 CNpc mob;mob.scene=&dungeon;
 mob.id=99;NpcDied(&mob,&a,cdrSuicide);NpcDied(&mob,nullptr,0);mob.id=100;mob.summon=true;NpcDied(&mob,&a,0);mob.summon=false;mob.point.nMediumGroupID=2;NpcDied(&mob,&a,0);mob.point.nMediumGroupID=1;
 mob.host=1;NpcDied(&mob,&a,0);mob.host=0;mob.dead=false;mob.hp=1;NpcDied(&mob,&a,0);mob.dead=true;mob.hp=0;
 for(unsigned id=100;id<110;++id){mob.id=id;NpcDied(&mob,&a,0);NpcDied(&mob,&a,0);assert(!a.GetVariable(ScoreSlot));}
 assert(!a.GetVariable(Milestone)&&!b.GetVariable(Milestone));mob.id=110;NpcDied(&mob,&a,0);
 assert(a.GetVariable(ScoreSlot)==1&&b.GetVariable(ScoreSlot)==1&&a.GetVariable(CompleteVar)==1&&a.saves==1);
 assert(!a.GetVariable(Milestone)&&!a.GetVariable(ClaimVar));
 a.scene=b.scene=&city;a.bag.failItem=errItemBagFull;select(a,84003);assert(!a.GetVariable(Milestone)&&a.bag.silver==0);a.bag.failItem=0;
 a.bag.failMoney=11;select(a,84003);assert(!a.GetVariable(Milestone)&&a.bag.items[2411]==0);a.bag.failMoney=0;
 select(a,84003);assert(a.GetVariable(Milestone)==1&&a.GetVariable(ClaimVar)==1&&a.bag.items[2411]==1&&a.bag.silver==Silver&&a.exp==Experience);
 select(a,84004);assert(a.bag.items[2421]==0&&a.bag.silver==Silver&&a.exp==Experience);
 // Normal role save/reload keeps the daily receipt and unclaimed partner score.
 CRole reloaded=a;reloaded.session=9;w.roles[1]=&reloaded;select(reloaded,84005);assert(reloaded.bag.items[2431]==0&&reloaded.exp==Experience);
 CRole partner=b;partner.session=9;w.roles[2]=&partner;select(partner,84004);assert(partner.bag.items[2421]==1&&partner.GetVariable(Milestone)==1);
 w.time+=86400;select(reloaded,84005);assert(reloaded.bag.items[2431]==0&&reloaded.GetVariable(Milestone)==1);
 Objective objective;for(unsigned id=1;id<=1000;++id)assert(!objective.Record(id,80,1,false,false,true));assert(objective.deaths.empty());
 SceneRemoved(&dungeon);std::cout<<"host_test passed: normal admission, real target deaths, reward/receipt, rejection and reload boundaries\n";
}


