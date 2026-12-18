#pragma once
#include <cstdio>
namespace cqyh { namespace user_feedback {
inline const char* LowLevel(){return reinterpret_cast<const char*>(u8"等级不足无法操作");}
inline const char* UpgradeCap(){return reinterpret_cast<const char*>(u8"已经+7无法继续升级");}
inline void Luck(char* out,unsigned size,int before,int after){
 const char* result=after>before?reinterpret_cast<const char*>(u8"祝福成功"):after<before?reinterpret_cast<const char*>(u8"祝福失败，幸运下降"):reinterpret_cast<const char*>(u8"祝福未生效，幸运不变");
 ::snprintf(out,size,reinterpret_cast<const char*>(u8"%s，当前武器幸运%+d。"),result,after);
}
}}
