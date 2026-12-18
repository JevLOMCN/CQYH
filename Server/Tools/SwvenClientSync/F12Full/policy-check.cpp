#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cstring>
#include "D:/1.05/1.05CQYH/CQYH/Server/NewServer/inc/gameworld/ws_client_settings_policy.h"
#include "D:/1.05/1.05CQYH/CQYH/Server/NewServer/inc/gameworld/ws_battle_policy.h"
#include "D:/1.05/1.05CQYH/CQYH/Server/NewServer/inc/gameworld/ws_f12_protect.h"
int n=0;void C(bool x){++n;if(!x){printf("FAIL %d\n",n);exit(1);}}
int main(){using namespace cqyh;std::uint32_t tail=0;
 for(int rows:{0,1,127,2048})for(unsigned count:{128,256}){C(client_settings::Layout(4+rows*6+count*4,rows,tail));C(tail==count*4);}
 for(int rows:{-1,2049,2147483647})C(!client_settings::Layout(1028,rows,tail));
 for(unsigned bad:{0u,3u,4u,511u,1027u,1029u})C(!client_settings::Layout(bad,0,tail));
 std::int32_t settings[256]{};std::int32_t old[128];for(int i=0;i<128;i++)old[i]=0x1020304*i;
 C(client_settings::Layout(516,0,tail));memcpy(settings,old,tail);for(int i=0;i<128;i++)C(settings[i]==old[i]);for(int i=128;i<256;i++)C(settings[i]==0);
 unsigned char request[26]{};request[0]=0x84;request[1]=3; // command900
 battle::Options o;C(battle::DecodeCurrent(request,26,o)&&!o.enabled);
 request[2]=0xbb;request[3]=(6<<2)|3;request[6]=10<<2;request[7]=10;request[8]=30;request[10]=123;request[14]=10;request[18]=11;
 C(battle::DecodeCurrent(request,26,o));C(o.enabled&&o.idleItem&&o.loot&&o.reserve&&o.fightFirst&&o.ownLoot&&o.noSteal&&o.valuableFirst);C(o.range==10&&o.lootRange==10&&o.slots==6&&o.idleSeconds==30&&o.item==123&&o.spell==10&&o.secondarySpell==11);
 request[7]=0;C(!battle::DecodeCurrent(request,26,o));request[7]=10;request[10]=0;C(!battle::DecodeCurrent(request,26,o));
 C(client_settings::Layout(1060,0,tail)&&tail==1024);
 f12::DamageRule rule{true,100,80005};C(!f12::TriggerDamage(rule,100,true,false));C(f12::TriggerDamage(rule,101,false,false));C(!f12::TriggerDamage(rule,101,false,true));C(f12::TriggerDamage(rule,101,true,true));C(!f12::TriggerDamage(rule,0,true,true));rule.enabled=false;C(!f12::TriggerDamage(rule,999,true,false));
 printf("PASS %d save-tail migration and current battle semantics checks\n",n);
}
