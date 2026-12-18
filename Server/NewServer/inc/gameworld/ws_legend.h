#pragma once
#include "role.h"
#include "attribute_def.h"
namespace cqyh::legend {
constexpr int LevelSlot=1930, WeekSlot=1931, ClaimSlot=1932, ExchangeSlot=1933;
constexpr int WeeklyLimit=20, PushBasisPoints=100;
inline int Required(int step){return 50+step;}
struct Rule{int a,v,b,w,item,cost,power;const char8_t* tip;};
// Positive codes are native attributes. Negative codes index the existing extended effects.
inline constexpr Rule rules[7][20]={
{
 {catMaxPhyDef,1,catMagDef,1,95001,5,4,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,10,catMaxMp,12,95001,5,4,u8"体力值:10<br>魔法值:12"},
 {-79,20,0,0,95001,10,4,u8"流血强化:20"},
 {-81,15,0,0,95001,10,4,u8"减速抵抗:15"},
 {-101,0,-102,1,95001,15,4,u8"神圣伤害:0-1"},
 {catMaxPhyDef,1,catMagDef,1,95001,15,5,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,13,catMaxMp,15,95001,15,5,u8"体力值:13<br>魔法值:15"},
 {-69,15,0,0,95001,20,5,u8"破物防:15"},
 {-82,15,0,0,95001,20,5,u8"定身抵抗:15"},
 {catPhyAtk,0,catMaxPhyAtk,1,95001,30,5,u8"攻击:0-1"},
 {catMaxPhyDef,1,catMagDef,1,95002,40,6,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,16,catMaxMp,10,95002,50,6,u8"体力值:16<br>魔法值:10"},
 {-79,20,0,0,95002,60,6,u8"流血强化:20"},
 {-81,15,0,0,95002,80,6,u8"减速抵抗:15"},
 {-101,0,-102,1,95002,100,6,u8"神圣伤害:0-1"},
 {catMaxPhyDef,1,catMagDef,1,95002,100,6,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,16,catMaxMp,10,95002,100,6,u8"体力值:16<br>魔法值:10"},
 {-69,15,0,0,95002,100,6,u8"破物防:15"},
 {-82,15,0,0,95002,100,6,u8"定身抵抗:15"},
 {catPhyAtk,0,catMaxPhyAtk,1,95002,150,6,u8"攻击:0-1"},
},
{
 {catPhyDef,1,catMaxMagDef,1,95001,5,4,u8"防御:1-0<br>魔防:0-1"},
 {catMaxHp,5,catMaxMp,25,95001,5,4,u8"体力值:5<br>魔法值:25"},
 {-80,20,0,0,95001,10,4,u8"灼烧强化:20"},
 {-81,15,0,0,95001,10,4,u8"减速抵抗:15"},
 {-101,0,-102,1,95001,15,4,u8"神圣伤害:0-1"},
 {catPhyDef,1,catMaxMagDef,1,95001,15,5,u8"防御:1-0<br>魔防:0-1"},
 {catMaxHp,6,catMaxMp,30,95001,15,5,u8"体力值:6<br>魔法值:30"},
 {-70,15,0,0,95001,20,5,u8"破魔防:15"},
 {-82,15,0,0,95001,20,5,u8"定身抵抗:15"},
 {catMagAtk,0,catMaxMagAtk,1,95001,30,5,u8"魔法:0-1"},
 {catPhyDef,1,catMaxMagDef,1,95002,40,6,u8"防御:1-0<br>魔防:0-1"},
 {catMaxHp,8,catMaxMp,25,95002,50,6,u8"体力值:8<br>魔法值:25"},
 {-80,20,0,0,95002,60,6,u8"灼烧强化:20"},
 {-81,15,0,0,95002,80,6,u8"减速抵抗:15"},
 {-101,0,-102,1,95002,100,6,u8"神圣伤害:0-1"},
 {catPhyDef,1,catMaxMagDef,1,95002,100,6,u8"防御:1-0<br>魔防:0-1"},
 {catMaxHp,8,catMaxMp,25,95002,100,6,u8"体力值:8<br>魔法值:25"},
 {-70,15,0,0,95002,100,6,u8"破魔防:15"},
 {-82,15,0,0,95002,100,6,u8"定身抵抗:15"},
 {catMagAtk,0,catMaxMagAtk,1,95002,150,6,u8"魔法:0-1"},
},
{
 {catMaxPhyDef,1,catMagDef,1,95001,5,4,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,8,catMaxMp,15,95001,5,4,u8"体力值:8<br>魔法值:15"},
 {-79,20,0,0,95001,10,4,u8"流血强化:20"},
 {-81,15,0,0,95001,10,4,u8"减速抵抗:15"},
 {-101,0,-102,1,95001,15,4,u8"神圣伤害:0-1"},
 {catMaxPhyDef,1,catMagDef,1,95001,15,5,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,10,catMaxMp,20,95001,15,5,u8"体力值:10<br>魔法值:20"},
 {-69,15,0,0,95001,20,5,u8"破物防:15"},
 {-82,15,0,0,95001,20,5,u8"定身抵抗:15"},
 {catStabAtk,0,catMaxStabAtk,1,95001,30,5,u8"刺术:0-1"},
 {catMaxPhyDef,1,catMagDef,1,95002,40,6,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,13,catMaxMp,15,95002,50,6,u8"体力值:13<br>魔法值:15"},
 {-79,20,0,0,95002,60,6,u8"流血强化:20"},
 {-81,15,0,0,95002,80,6,u8"减速抵抗:15"},
 {-101,0,-102,1,95002,100,6,u8"神圣伤害:0-1"},
 {catMaxPhyDef,1,catMagDef,1,95002,100,6,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,13,catMaxMp,15,95002,100,6,u8"体力值:13<br>魔法值:15"},
 {-69,15,0,0,95002,100,6,u8"破物防:15"},
 {-82,15,0,0,95002,100,6,u8"定身抵抗:15"},
 {catStabAtk,0,catMaxStabAtk,1,95002,150,6,u8"刺术:0-1"},
},
{
 {catPhyDef,1,catMaxMagDef,1,95001,5,4,u8"防御:1-0<br>魔防:0-1"},
 {catMaxHp,6,catMaxMp,20,95001,5,4,u8"体力值:6<br>魔法值:20"},
 {-79,20,0,0,95001,10,4,u8"流血强化:20"},
 {-81,15,0,0,95001,10,4,u8"减速抵抗:15"},
 {-101,0,-102,1,95001,15,4,u8"神圣伤害:0-1"},
 {catPhyDef,1,catMaxMagDef,1,95001,15,5,u8"防御:1-0<br>魔防:0-1"},
 {catMaxHp,9,catMaxMp,25,95001,15,5,u8"体力值:9<br>魔法值:25"},
 {-69,15,0,0,95001,20,5,u8"破物防:15"},
 {-82,15,0,0,95001,20,5,u8"定身抵抗:15"},
 {catArcheryAtk,0,catMaxArcheryAtk,1,95001,30,5,u8"弓术:0-1"},
 {catPhyDef,1,catMaxMagDef,1,95002,40,6,u8"防御:1-0<br>魔防:0-1"},
 {catMaxHp,11,catMaxMp,20,95002,50,6,u8"体力值:11<br>魔法值:20"},
 {-79,20,0,0,95002,60,6,u8"流血强化:20"},
 {-81,15,0,0,95002,80,6,u8"减速抵抗:15"},
 {-101,0,-102,1,95002,100,6,u8"神圣伤害:0-1"},
 {catPhyDef,1,catMaxMagDef,1,95002,100,6,u8"防御:1-0<br>魔防:0-1"},
 {catMaxHp,11,catMaxMp,20,95002,100,6,u8"体力值:11<br>魔法值:20"},
 {-69,15,0,0,95002,100,6,u8"破物防:15"},
 {-82,15,0,0,95002,100,6,u8"定身抵抗:15"},
 {catArcheryAtk,0,catMaxArcheryAtk,1,95002,150,6,u8"弓术:0-1"},
},
{
 {catPhyDef,1,catMaxMagDef,1,95001,5,4,u8"防御:1-0<br>魔防:0-1"},
 {catMaxHp,6,catMaxMp,20,95001,5,4,u8"体力值:6<br>魔法值:20"},
 {-80,20,0,0,95001,10,4,u8"灼烧强化:20"},
 {-81,15,0,0,95001,10,4,u8"减速抵抗:15"},
 {-101,0,-102,1,95001,15,4,u8"神圣伤害:0-1"},
 {catPhyDef,1,catMaxMagDef,1,95001,15,5,u8"防御:1-0<br>魔防:0-1"},
 {catMaxHp,9,catMaxMp,25,95001,15,5,u8"体力值:9<br>魔法值:25"},
 {-70,15,0,0,95001,20,5,u8"破魔防:15"},
 {-82,15,0,0,95001,20,5,u8"定身抵抗:15"},
 {catTaoAtk,0,catMaxTaoAtk,1,95001,30,5,u8"道术:0-1"},
 {catPhyDef,1,catMaxMagDef,1,95002,40,6,u8"防御:1-0<br>魔防:0-1"},
 {catMaxHp,11,catMaxMp,20,95002,50,6,u8"体力值:11<br>魔法值:20"},
 {-80,20,0,0,95002,60,6,u8"灼烧强化:20"},
 {-81,15,0,0,95002,80,6,u8"减速抵抗:15"},
 {-101,0,-102,1,95002,100,6,u8"神圣伤害:0-1"},
 {catPhyDef,1,catMaxMagDef,1,95002,100,6,u8"防御:1-0<br>魔防:0-1"},
 {catMaxHp,11,catMaxMp,20,95002,100,6,u8"体力值:11<br>魔法值:20"},
 {-70,15,0,0,95002,100,6,u8"破魔防:15"},
 {-82,15,0,0,95002,100,6,u8"定身抵抗:15"},
 {catTaoAtk,0,catMaxTaoAtk,1,95002,150,6,u8"道术:0-1"},
},
{
 {catMaxPhyDef,1,catMagDef,1,95001,5,4,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,10,catMaxMp,12,95001,5,4,u8"体力值:10<br>魔法值:12"},
 {-79,20,0,0,95001,10,4,u8"流血强化:20"},
 {-81,15,0,0,95001,10,4,u8"减速抵抗:15"},
 {-101,0,-102,1,95001,15,4,u8"神圣伤害:0-1"},
 {catMaxPhyDef,1,catMagDef,1,95001,15,5,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,13,catMaxMp,15,95001,15,5,u8"体力值:13<br>魔法值:15"},
 {-69,15,0,0,95001,20,5,u8"破物防:15"},
 {-82,15,0,0,95001,20,5,u8"定身抵抗:15"},
 {catPhyAtk,0,catMaxPhyAtk,1,95001,30,5,u8"攻击:0-1"},
 {catMaxPhyDef,1,catMagDef,1,95002,40,6,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,16,catMaxMp,10,95002,50,6,u8"体力值:16<br>魔法值:10"},
 {-79,20,0,0,95002,60,6,u8"流血强化:20"},
 {-81,15,0,0,95002,80,6,u8"减速抵抗:15"},
 {-101,0,-102,1,95002,100,6,u8"神圣伤害:0-1"},
 {catMaxPhyDef,1,catMagDef,1,95002,100,6,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,16,catMaxMp,10,95002,100,6,u8"体力值:16<br>魔法值:10"},
 {-69,15,0,0,95002,100,6,u8"破物防:15"},
 {-82,15,0,0,95002,100,6,u8"定身抵抗:15"},
 {catPhyAtk,0,catMaxPhyAtk,1,95002,150,6,u8"攻击:0-1"},
},
{
 {catMaxPhyDef,1,catMagDef,1,95001,5,4,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,7,catMaxMp,27,95001,5,4,u8"体力值:7<br>魔法值:27"},
 {-80,20,0,0,95001,10,4,u8"灼烧强化:20"},
 {-81,15,0,0,95001,10,4,u8"减速抵抗:15"},
 {-101,0,-102,1,95001,15,4,u8"神圣伤害:0-1"},
 {catMaxPhyDef,1,catMagDef,1,95001,15,5,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,10,catMaxMp,32,95001,15,5,u8"体力值:10<br>魔法值:32"},
 {-70,15,0,0,95001,20,5,u8"破魔防:15"},
 {-82,15,0,0,95001,20,5,u8"定身抵抗:15"},
 {catMagAtk,0,catMaxMagAtk,1,95001,30,5,u8"魔法:0-1"},
 {catMaxPhyDef,1,catMagDef,1,95002,40,6,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,12,catMaxMp,30,95002,50,6,u8"体力值:12<br>魔法值:30"},
 {-80,20,0,0,95002,60,6,u8"灼烧强化:20"},
 {-81,15,0,0,95002,80,6,u8"减速抵抗:15"},
 {-101,0,-102,1,95002,100,6,u8"神圣伤害:0-1"},
 {catMaxPhyDef,1,catMagDef,1,95002,100,6,u8"防御:0-1<br>魔防:1-0"},
 {catMaxHp,12,catMaxMp,30,95002,100,6,u8"体力值:12<br>魔法值:30"},
 {-70,15,0,0,95002,100,6,u8"破魔防:15"},
 {-82,15,0,0,95002,100,6,u8"定身抵抗:15"},
 {catMagAtk,0,catMaxMagAtk,1,95002,150,6,u8"魔法:0-1"},
},
};
static_assert(clsWarrior==0&&clsMage==1&&clsRogue==2&&clsArcher==3&&clsTaoist==4&&clsSpear==5&&clsSorcerer==6);
inline int Level(CRole* r){
 if(!r||unsigned(r->GetClass())>=7)return 0;
 int n=r->GetVariable(LevelSlot);
 return n>0&&n<=20?n:0;
}
// A rush scans its targets in both preparation and execution. Use one
// repeatable roll for the same cast and target, independent of frame delay.
inline bool Push(CCharacter* caster,CCharacter* target,unsigned serial,unsigned started){
 if(!caster||!target||caster==target||caster->GetObjType()!=otRole||target->GetObjType()!=otRole||
    caster->GetLevel()!=target->GetLevel())return false;
 const unsigned chance=Level(static_cast<CRole*>(caster))*PushBasisPoints;
 if(!chance)return false;
 unsigned h=caster->GetObjID()*0x9e3779b9u+target->GetObjID();
 h=(h^serial)*0x85ebca6bu+started;
 h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;
 return h%10000u<chance;
}
inline bool PushSkill(int id,int rune){
 switch(id){
 case 1202:case 25312:case 25313:case 2532:case 2550:case 25502:case 25504:case 3018:return true;
 case 2537:return rune==1;
 default:return false;
 }
}
template<class F> inline void Each(CRole* r,F fn){
 int count=Level(r);for(int i=0;i<count;++i)fn(rules[r->GetClass()][i]);
}
}
