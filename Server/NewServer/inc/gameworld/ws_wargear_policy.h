#pragma once
#include "char_def.h"
namespace cqyh { namespace wargear {
constexpr bool Equipment(int id){return id>=99999100&&id<=99999118;}
constexpr bool ClassAllowed(int id,int cls){
 if(id==422)return cls==clsWarrior; // Legacy level-one blood stone, not shared HP/MP stone421.
 if(!Equipment(id))return true;
 if(id==99999118)return cls>=0&&cls<7;
 constexpr int classes[]={clsWarrior,clsWarrior,clsMage,clsMage,clsTaoist,clsTaoist,clsRogue,clsRogue,clsArcher,clsArcher,clsSpear,clsSpear,clsWarrior,clsMage,clsTaoist,clsRogue,clsArcher,clsSpear};
 return cls==classes[id-99999100];
}
struct Effect{int hp,mp,flat,hitHeal,hitBonus;bool tao,arrow;};
constexpr Effect Data(int id){
 Effect e{};
 if(id==99999100||id==99999101)e.hp=10;
 if(id==99999102||id==99999103)e.mp=15;
 if(id==99999110||id==99999111){e.hp=10;e.mp=10;}
 if(id>=99999112&&id<=99999117){e.hp=15;e.mp=21;}
 if(id==99999118){e.hp=10;e.mp=15;e.tao=true;e.arrow=true;}
 if(id==99999104||id==99999105||id==99999114)e.tao=true;
 if(id==99999108||id==99999109||id==99999116)e.arrow=true;
 if(id==99999104||id==99999109||id==99999116)e.flat=2;
 if(id==99999105||id==99999114)e.flat=3;
 if(id==99999108)e.flat=1;
 if(id==99999106||id==99999107)e.hitHeal=10;
 // Descriptions promise a large hit increase but contain no numeric amount.
 // Reconstructed tuning: 3000/10000; this is not a recovered official value.
 if(id==99999103||id==99999109||id==99999113||id==99999116)e.hitBonus=3000;
 return e;
}
constexpr int Recovery(int rate,int missing,int durability){return rate<=0||missing<=0||durability<=0?0:(rate<missing?(rate<durability?rate:durability):(missing<durability?missing:durability));}
}}
