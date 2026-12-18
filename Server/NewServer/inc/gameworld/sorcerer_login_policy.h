#pragma once
namespace cqyh::ws {
struct SorcererLoginRepair {bool learnNormal;bool unlockNormal;bool equipNormal;};
constexpr SorcererLoginRepair SorcererLoginPolicy(int classId,bool learned3200,int normalSpell,bool locked){
 if(classId!=6)return{false,false,false};
 return{!learned3200,locked&&(normalSpell==0||normalSpell==3200),normalSpell==0};
}
}
