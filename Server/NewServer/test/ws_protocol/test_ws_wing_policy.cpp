#include "ws_wing_policy.h"
#include <cstdio>
#include <cstdlib>
int main(){int n=0;auto check=[&](bool v){++n;if(!v)std::exit(1);};using cqyh::appearance::WingPolicy;
 WingPolicy p;check(p.Valid());check(p.monsterRate==500&&p.redMoonRate==1500&&p.shieldRate==3000&&p.featherRate==1000);
 check(p.ParseLine("MonsterCycleMs=12000 # editable"));check(p.monsterCycleMs==12000);
 check(p.ParseLine("MonsterDurationMs=5000"));check(p.Valid());
 check(!p.ParseLine("MonsterRate=10001"));check(p.monsterRate==500);
 check(!p.ParseLine("MonsterRate=-1"));check(!p.ParseLine("MonsterRate=1x"));check(!p.ParseLine("Unknown=1"));
 check(!p.ParseLine("MonsterRate=999999999999999999999999"));
 check(p.ParseLine("RedMoonFleshNpcIds=11, 22,11"));check(p.redMoonFlesh.size()==2&&p.redMoonFlesh.count(22));
 check(!p.ParseLine("RedMoonFleshNpcIds=11,-2"));check(p.redMoonFlesh.size()==2);
 check(p.ParseLine("RedMoonFleshNpcIds="));check(p.redMoonFlesh.empty());
 check(p.ParseLine("MonsterDurationMs=13000"));check(!p.Valid());
 check(!p.ParseLine("ShieldDurationMs=0"));check(p.ParseLine("ShieldDurationMs=600000"));check(!p.ParseLine("ShieldDurationMs=600001"));
 using cqyh::appearance::WithEarnedWingMilestones;
 constexpr std::uint32_t otherWings = (1u << 0) | (1u << 20) | (1u << 29);
 check(WithEarnedWingMilestones(0, 0) == 0);
 check(WithEarnedWingMilestones(otherWings, 19) == otherWings);
 check(WithEarnedWingMilestones(otherWings, 20) == (otherWings | 2u));
 check(WithEarnedWingMilestones(otherWings, 39) == (otherWings | 2u));
 check(WithEarnedWingMilestones(otherWings, 40) == (otherWings | 6u));
 check(WithEarnedWingMilestones(otherWings, 59) == (otherWings | 6u));
 check(WithEarnedWingMilestones(otherWings, 60) == (otherWings | 14u));
 check(WithEarnedWingMilestones(WithEarnedWingMilestones(otherWings | 4u, 100), 100) == (otherWings | 14u));
 check(WithEarnedWingMilestones(otherWings | 8u, 20) == (otherWings | 10u));
 std::printf("%d wing policy checks passed\n",n);
}
