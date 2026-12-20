#include "ws_battle_policy.h"
#include "ws_privilege_protocol.h"
#include <iostream>
#include <cstdlib>
using namespace cqyh;
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"line "<<__LINE__<<": "<<#x<<"\n";std::exit(1);}}while(0)
int main(){
 // Shipping panel: combat-first, 20-cell patrol, automatic 12-cell loot, own only.
 unsigned char panel[26]={0x84,3,0xc9,0x19,0,0,12<<2,20};
 battle::Options cfg;
 CHECK(battle::DecodeCurrent(panel,sizeof(panel),cfg));
 CHECK(cfg.enabled&&cfg.fightFirst&&cfg.range==20&&cfg.loot&&cfg.lootRange==12&&cfg.ownLoot);
 for(bool fight:{false,true})for(bool loot:{false,true})
 for(int mob:{-1,1,2,12,20,21,128})for(int item:{-1,0,1,2,12,13})for(bool eligible:{false,true}){
   cfg.fightFirst=fight;cfg.loot=loot;
   bool canPick=loot&&eligible&&item>=0&&item<=12;
   bool expected=canPick&&(mob<0||item<mob||(item==mob&&!fight));
   CHECK(battle::LootWins(cfg,eligible&&item<=12?item:-1,mob)==expected);
 }
 CHECK(battle::Steps(-1,-1)==1&&battle::Steps(0,0)==0&&battle::Steps(3,-4)==4);
 for(int x=0;x<64;x++)for(int y=0;y<64;y++)for(int r:{0,12,20,63,100}){
   bool seen[11][11]{};
   battle::VisitSquare(x,y,r,16,[&](int i,int j){
      CHECK(i>=0&&j>=0&&i<11&&j<11&&!seen[i][j]);seen[i][j]=true;
   });
   for(int i=0;i<11;i++)for(int j=0;j<11;j++)
     CHECK(seen[i][j]==(16*i<=x+r&&16*i+15>=x-r&&16*j<=y+r&&16*j+15>=y-r));
 }
 unsigned char p[25]{};p[0]=9;p[1]=1;p[2]=1;p[3]=20;p[16]=1;p[17]=5;
 battle::Options o;CHECK(battle::Decode(p,25,o));CHECK(o.enabled&&o.range==20&&o.loot&&o.lootRange==5);
 for(unsigned n=0;n<25;++n)CHECK(!battle::Decode(p,n,o));
 for(unsigned field:{2,4,16,18,20,21,22,23}){auto save=p[field];p[field]=2;CHECK(!battle::Decode(p,25,o));p[field]=save;}
 p[3]=0;CHECK(!battle::Decode(p,25,o));p[3]=101;CHECK(!battle::Decode(p,25,o));p[3]=100;CHECK(battle::Decode(p,25,o));
 p[4]=1;CHECK(!battle::Decode(p,25,o));p[5]=60;p[7]=1;CHECK(battle::Decode(p,25,o));p[6]=128;CHECK(!battle::Decode(p,25,o));p[6]=0;
 p[15]=128;CHECK(!battle::Decode(p,25,o));p[15]=0;p[14]=1;CHECK(!battle::Decode(p,25,o));p[14]=0;
 p[2]=0;p[3]=0;CHECK(battle::Decode(p,25,o)&&!o.enabled);p[2]=1;p[3]=20;p[4]=0;
 for(unsigned slots=0;slots<=100;++slots)for(unsigned free=0;free<=100;++free){o.reserve=true;o.slots=slots;CHECK(battle::CanLoot(true,free,o));CHECK(battle::CanLoot(false,free,o)==(free>slots));o.reserve=false;CHECK(battle::CanLoot(false,free,o)==(free>0));}
 CHECK(battle::InRange(100,100,0,0,100));CHECK(!battle::InRange(101,0,0,0,100));CHECK(!battle::InRange(0,-101,0,0,100));
 battle::Avoid avoid;avoid.Add(12,100);CHECK(avoid.Has(12,99));CHECK(!avoid.Has(12,100));avoid.Add(12,200);CHECK(avoid.Has(12,199));
 for(unsigned i=100;i<10000;++i)avoid.Add(i,500);CHECK(avoid.entries.size()==16);CHECK(!avoid.Has(12,0));
 CHECK(battle::Prefer(10,2,10,3));CHECK(!battle::Prefer(10,3,10,2));CHECK(battle::Prefer(9,100,10,1));
 for(unsigned id:{265,267,269}){
  unsigned length=id==265?25:id==267?282:6;std::vector<unsigned char> wire(length);wire[0]=id&255;wire[1]=id>>8;if(id==265){wire[2]=1;wire[3]=20;}
  if(id==267)for(unsigned i=2;i<length;++i)wire[i]=static_cast<unsigned char>(i);
  auto result=ws::DecodePrivilegeInbound(wire);CHECK(result.status==ws::Status::Ok);CHECK(result.bytes.size()==length+4);CHECK(battle::Read(result.bytes.data(),2)==511);CHECK(battle::Read(result.bytes.data()+2,2)==length+4);CHECK(battle::Read(result.bytes.data()+4,2)==id);
  for(unsigned i=2;i<length;++i)CHECK(wire[i]==result.bytes[i+4]);
  wire.pop_back();CHECK(ws::DecodePrivilegeInbound(wire).status==ws::Status::Malformed);
 }
 unsigned char pause[]={13,1,2,0,0,0};CHECK(ws::DecodePrivilegeInbound(pause).status==ws::Status::Malformed);
 unsigned char stop[25]{};stop[0]=9;stop[1]=1;CHECK(ws::DecodePrivilegeInbound(stop).status==ws::Status::Ok);
 unsigned char sync[]={255,1,10,0,114,1,1,0,0,0};auto r=ws::EncodePrivilegeOutbound(sync);CHECK(r.status==ws::Status::Ok&&r.bytes.size()==6&&r.bytes[2]==1);
 std::cout<<checks<<" checks passed\n";
}
