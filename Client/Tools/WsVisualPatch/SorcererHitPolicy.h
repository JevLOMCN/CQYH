#pragma once
#include <cstdint>
#include <initializer_list>
namespace ws::sorcerer_hit {
inline constexpr std::uintptr_t TemplateLookupRva=0x1104a40;
inline constexpr std::uint8_t TemplatePrefix[]={0x48,0x83,0xec,0x18,0x41,0x0f,0xb6,0xc0,0x44,0x0f,0xb6,0xd2};
// Only the first, body-feedback lookup in the actual normal/critical branches.
// The subsequent elemental lookup must remain unchanged (no duplicate effects).
constexpr bool BodyLookup(unsigned skill,int delta,int hit,int element,int result,std::uintptr_t caller){
 const bool sorcerer=(skill>=3200&&skill<=3220)||(skill>=32000&&skill<=32209);
 return sorcerer&&delta<0&&(hit==0||hit==13)&&element==0&&
   ((result==6&&caller==0xbb2623)||(result==7&&caller==0xbb2677));
}
constexpr bool Eligible(unsigned skill,int delta,int targetType,int weapon,int hit,int element,int result,std::uintptr_t caller){
 return BodyLookup(skill,delta,hit,element,result,caller)&&(targetType==5||targetType==6)&&
   (weapon==1||weapon==13)&&(hit!=13||weapon==13);
}
struct Group {std::uint8_t weapon,hit,direction,padding;};
static_assert(sizeof(Group)==4);
// Preserve every valid authored mapping. Missing weapon1 may use the mapping
// moved to13 by the earlier resource repair; missing13 uses authored unarmed.
inline Group Fallback(const Group* groups,int count,int weapon){
 if(!groups||count<1||count>64)return {};
 for(int i=0;i<count;++i)if(groups[i].weapon==weapon&&groups[i].hit>0)return {};
 for(int source : {weapon==1?13:0,0,1})
  for(int i=0;i<count;++i)if(groups[i].weapon==source&&groups[i].hit>=1&&groups[i].hit<=6)return groups[i];
 return {};
}
// The shipping normal-hit branch treats only weapon1/2/4/5 as weapon-specific.
// For weapon13 it forwards the weapon byte13 as the hit-template index, even
// when that weapon's authored group has a valid hit. Recover that exact group
// instead of treating an existing group as proof that native selected it.
inline Group Resolve(const Group* groups,int count,int weapon,int nativeHit){
 if(!groups||count<1||count>64)return {};
 if(nativeHit==13&&weapon==13){
  for(int i=0;i<count;++i)
   if(groups[i].weapon==13&&groups[i].hit>=1&&groups[i].hit<=6)return groups[i];
 }
 return nativeHit==0?Fallback(groups,count,weapon):Group{};
}
}
