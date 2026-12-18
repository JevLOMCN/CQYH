#include "ws_physical_cadence_policy.h"
#include <cassert>
#include <cstdio>
using namespace cqyh::physical_cadence;
unsigned checks=0;void Check(bool x){++checks;if(!x){printf("FAIL %u\n",checks);std::abort();}}
int main(){
 // Bind to the production enum, not a duplicated stale WS/UI class ordering.
 static_assert(clsWarrior==0&&clsMage==1&&clsRogue==2&&clsArcher==3&&clsTaoist==4&&clsSpear==5&&clsSorcerer==6);
 struct Row{CHAR_CLASS_TYPE cls;int id,base;};
 const Row rows[]={{clsWarrior,1030,1030},{clsWarrior,1430,1030},{clsWarrior,1437,1030},{clsWarrior,1451,1030},
  {clsMage,2530,2530},{clsRogue,1530,1530},{clsArcher,2040,2040},{clsArcher,2041,2041},
  {clsTaoist,3000,3000},{clsSpear,1200,1200},{clsSpear,1600,1200},{clsSpear,1604,1200},{clsSpear,1607,1200},{clsSorcerer,3200,3200}};
 for(auto r:rows){Check(Base(r.cls,r.id)==r.base);for(int cls=clsPlayerBegin;cls<clsPlayerEnd;++cls)if(cls!=r.cls)Check(Base(cls,r.id)==0);}
 // Active casts and authored per-hit children retain their independent timing.
 for(int cls=clsPlayerBegin;cls<clsPlayerEnd;++cls)for(int id:{2531,3002,1531,1930,20410,1201,3201,3217,32010})Check(Base(cls,id)==0);
 for(int cls:{-1,int(clsPlayerEnd),99})for(auto r:rows)Check(Base(cls,r.id)==0);
 // Existing preparation, recovery, weapon/attack speed scaling and level-based
 // reduction inputs are untouched; compare their accepted turn lengths.
 Check(Frames(4,14,0,16,0,false)==18);
 Check(Frames(4,14,0,16,125,true)==16);
 Check(Frames(2,7,0,16,0,false)==9); // Real caller can provide a twice-speed scaled attack.
 Check(Frames(4,14,3,16,125,true)==19);
 Check(Frames(0,0,0,16,1000000,true)==1);
 int ownerA=0,ownerB=0;Clock clock;
 Check(clock.Remaining(&ownerA,100)==0);clock.Accept(&ownerA,100,18);
 Check(clock.Remaining(&ownerA,100)==18);Check(clock.Remaining(&ownerA,117)==1);Check(clock.Remaining(&ownerA,118)==0);
 Check(clock.Remaining(&ownerB,100)==0);clock.Accept(&ownerB,120,9);
 Check(clock.Remaining(&ownerA,120)==0&&clock.Remaining(&ownerB,120)==9);
 printf("PASS %u actual-enum cadence ownership, base-family and unchanged duration checks\n",checks);
}
