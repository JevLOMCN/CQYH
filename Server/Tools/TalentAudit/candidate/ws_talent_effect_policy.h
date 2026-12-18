#pragma once
#include "ws_talent_policy.h"
#include <limits>
namespace cqyh::talent {
enum class ExtendedAttribute { Hp,HolyMaximum,PhysicalResistance,MagicalResistance,PhysicalRecovery,MagicalRecovery };
struct Effect { int buff,kind;int values[6]; };
#include "ws_talent_effect_data.inc"
inline const Effect* FindEffect(int buff){for(const auto& effect:Effects)if(effect.buff==buff)return &effect;return nullptr;}
struct ExtendedStats {
 std::array<int,6> values{};
 int Get(ExtendedAttribute key)const{return values[static_cast<unsigned>(key)];}
 static ExtendedStats Selected(const State& state,int cls,int roleLevel){ExtendedStats result;if(cls<0||cls>=7)return result;for(int slot=0;slot<6;++slot){const auto& s=state.Get(slot);if(state.Ready(slot,roleLevel)!=Result::Ok||s.seal<0)continue;const auto& seal=Definitions[cls][slot].seals[s.seal];if(s.level<seal.level)continue;if(auto* effect=FindEffect(seal.buff))for(unsigned i=0;i<6;++i)result.values[i]+=effect->values[i];}return result;}
};
inline int MainAttackAttribute(int cls){constexpr int ids[7]={7,9,13,15,11,7,9};return cls>=0&&cls<7?ids[cls]:0;}
// Reference: class main-attack maximum * hit-recovery attribute *0.00045.
// 64-bit arithmetic avoids the reference's unchecked intermediate int product.
inline int RecoveryAmount(int mainAttackMaximum,int recovery){if(mainAttackMaximum<=0||recovery<=0)return 0;auto product=std::int64_t(mainAttackMaximum)*recovery;const auto maximum=std::int64_t((std::numeric_limits<int>::max)());if(product>=(maximum*100000+44)/45)return int(maximum);return int(product*45/100000);}
// A sampled holy roll is shared with the damage pipeline; do not roll here a
// second time. The reference divides this extra component by4 for multi-hit.
inline int HolyComponent(int sampled,int maximum,int hitCount,bool ignoreHoly){if(ignoreHoly||sampled<0||sampled>maximum||hitCount<1)return 0;return hitCount>1?sampled/4:sampled;}
// Explicit reconstruction: foreign85/86 exist in reference data without a
// damage consumer. Use the native RATE_MAX convention (210 means2.1%),
// independently of general damage resistance; never reinterpret an array ID.
inline int ResistanceAdjusted(int damage,int resistance){if(damage<=0)return 0;auto rate=(std::clamp)(resistance,0,10000);return int(std::int64_t(damage)*(10000-rate)/10000);}
}
