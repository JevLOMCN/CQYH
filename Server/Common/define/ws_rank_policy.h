#pragma once
#include "ranklist_def.h"
namespace cqyh { namespace ranking {
constexpr int WsMarker=0x10000;
constexpr int CurrentMarker=0x20000;
constexpr int CurrentCountMarker=0x40000000;
constexpr unsigned CurrentRequest=904;
constexpr unsigned CurrentIdentity=905;
inline bool CurrentValid(int type){return type>=0&&type<89;}
// Exact ERANK_LIST from the current MMOGame.u. Do not reuse the legacy IDs:
// current6/7 are class levels, current10 is total power, current70 is guild.
inline int CurrentNative(int type) {
    if(type>=0&&type<=5)return type;
    if(type>=11&&type<=15)return rlPowerWarrior+type-11;
    switch(type){
    case 6:return rlLevelSpear;case 7:return rlLevelSorcerer;
    case 10:return rlPower;case 16:return rlPowerSpear;case 17:return rlPowerSorcerer;
    case 20:return rlMoney;case 21:return rlAchievement;case 22:return rlMaster;case 23:return rlPkValue;
    case 24:return rlActivity02;case 25:return rlActivity03;case 26:return rlActivity04;
    case 33:return rlActivity01;case 34:return rlActivity05;case 35:return rlActivity06;
    case 36:return rlActivity07;case 37:return rlActivity08;
    case 54:return rlArena1v1;case 55:return rlArena1v1Warrior;
    case 56:return rlArena1v1Mage;case 57:return rlArena1v1Taoist;
    case 70:return rlGuild_Level;case 71:return rlGuild_Money;
    case 76:return rlGuild_Pow;case 77:return rlGuild_War;
    default:return -1; // No equivalent production activity score source.
    }
}
inline bool CurrentIsLevel(int type){return type>=0&&type<=7;}
inline int CurrentClass(int type){
    if(type>=1&&type<=7)return type-1;
    if(type>=11&&type<=17)return type-11;
    if(type>=55&&type<=61)return type-55;
    return -1;
}
inline int Native(int ws) {
    if(ws>=0&&ws<rlTotal&&(ws<36||ws>39))return ws;
    switch(ws){case 36:return rlLevelSpear;case 37:return rlPowerSpear;
    case 38:return rlLevelSorcerer;case 39:return rlPowerSorcerer;default:return -1;}
}
inline bool IsLevel(int ws){const int id=Native(ws);return (id>=rlLevel&&id<=rlLevelArcher)||id==rlLevelSpear||id==rlLevelSorcerer;}
inline bool Decode(int encoded,int& native,int& ws){
    if(encoded&CurrentMarker){
        if((encoded&~0x2ffff)!=0)return false;
        ws=(encoded>>8)&255;native=CurrentNative(ws);
        return CurrentValid(ws)&&(encoded&255)==(native<0?255:native);
    }
    if((encoded&~0x1ffff)!=0)return false;
    ws=(encoded&WsMarker)?((encoded>>8)&255):-1;
    native=(encoded&WsMarker)?(encoded&255):encoded;
    return native>=0&&native<rlTotal&&(ws<0||Native(ws)==native);
}
}}
