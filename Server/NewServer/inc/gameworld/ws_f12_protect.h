#pragma once
#include <cstdint>
class CRole;class CCharacter;
namespace cqyh { namespace f12 {
struct DamageRule {bool enabled=false;unsigned threshold=0,item=0;};
struct BasicRule {bool enabled=false;unsigned item=0,threshold=0,resource=0,intervalMs=2000;};
// Current353 sender rows0/2 use missing HP; rows4/6 use remaining MP.
// Units are absolute HP/MP, confirmed by the user's current F12 screenshot.
inline bool TriggerBasic(const BasicRule& rule,int hp,int maxHp,int mp,int maxMp) {
 if(!rule.enabled||!rule.item||hp<=0)return false;
 if(rule.resource==0)return maxHp>hp&&rule.threshold>0&&unsigned(maxHp-hp)>=rule.threshold;
 return rule.resource==1&&maxMp>mp&&mp>=0&&unsigned(mp)<=rule.threshold;
}
inline unsigned BasicInterval(const BasicRule& rule,bool instant) {
 const unsigned requested=rule.intervalMs?rule.intervalMs:2000u;
 return requested<(instant?2000u:50u)?(instant?2000u:50u):requested;
}
inline bool TriggerDamage(const DamageRule& rule,int actual,bool player,bool onlyPlayer) {
 return rule.enabled&&rule.threshold>0&&rule.item>0&&actual>0&&unsigned(actual)>rule.threshold&&(!onlyPlayer||player);
}
void OnDamage(CRole* target,CCharacter* attacker,int actualDamage);
bool LoadProtection(CRole* role,const unsigned char* data,unsigned size);
unsigned SaveProtection(CRole* role,unsigned char* data);
}}
