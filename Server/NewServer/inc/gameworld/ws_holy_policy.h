#pragma once
// From client item_armor.txt MaxHolyLv and holy_attack.txt, December 2026.
// The native v3/v4 socket field has three byte-wide colors and an unused
// fourth byte. Only recognized weapons with the marker carry holy progress.
// Keep all three socket colors, runes, ordinary upgrades and affixes intact.
namespace cqyh::holy_stone {
struct Step {int low,high,power;};
inline constexpr Step Stats[]={
    {0,0,0}, // 0
    {0,1,3}, // 1
    {0,2,6}, // 2
    {1,2,9}, // 3
    {1,3,12}, // 4
    {1,4,15}, // 5
    {2,4,18}, // 6
    {2,5,21}, // 7
    {2,6,24}, // 8
    {3,6,27}, // 9
    {3,7,30}, // 10
    {3,8,33}, // 11
    {4,8,36}, // 12
    {4,9,39}, // 13
    {4,10,42}, // 14
    {5,10,45}, // 15
    {5,11,48}, // 16
    {5,12,51}, // 17
    {6,12,54}, // 18
    {6,13,57}, // 19
    {6,14,60}, // 20
    {7,14,63}, // 21
    {7,15,66}, // 22
    {7,16,69}, // 23
    {8,16,72}, // 24
    {8,17,75}, // 25
    {8,18,78}, // 26
    {9,18,81}, // 27
    {9,19,84}, // 28
    {9,20,87}, // 29
    {10,20,90}, // 30
    {10,21,93}, // 31
    {10,22,96}, // 32
    {11,22,99}, // 33
    {11,23,102}, // 34
    {11,24,105}, // 35
    {12,24,108}, // 36
    {12,25,111}, // 37
    {12,26,114}, // 38
    {13,26,117}, // 39
    {13,27,120}, // 40
    {13,28,123}, // 41
    {14,28,126}, // 42
    {14,29,129}, // 43
    {14,30,132}, // 44
    {15,30,135}, // 45
    {15,31,138}, // 46
    {15,32,141}, // 47
    {16,32,144}, // 48
    {16,33,147}, // 49
    {16,34,150}, // 50
    {17,34,153}, // 51
    {17,35,156}, // 52
    {17,36,159}, // 53
    {18,36,162}, // 54
    {18,37,165}, // 55
    {18,38,168}, // 56
    {19,38,171}, // 57
    {19,39,174}, // 58
    {19,40,177}, // 59
    {20,40,180}, // 60
};
inline constexpr int Cap(unsigned id){
    switch(id){
    case 89900001:
    case 89900002:
    case 89900003:
    case 99900001:
    case 99900051:
    case 99900070:
    case 99900071:
    case 99900099:
    case 99900100:
    case 99900199:
    case 99900200:
        return 10;
    case 99900002:
    case 99900003:
    case 99900004:
    case 99900005:
    case 99900006:
    case 99900007:
    case 99900008:
    case 99900009:
    case 99900010:
    case 99900011:
    case 99900012:
    case 99900013:
    case 99900014:
    case 99900015:
    case 99900016:
    case 99900017:
    case 99900018:
    case 99900019:
    case 99900020:
    case 99900021:
    case 99900022:
    case 99900023:
    case 99900024:
    case 99900030:
    case 99900034:
    case 99900035:
    case 99900036:
    case 99900046:
    case 99900047:
    case 99900052:
    case 99900053:
    case 99900054:
    case 99900055:
    case 99900061:
    case 99900072:
    case 99900073:
    case 99900074:
    case 99900075:
    case 99900076:
    case 99900091:
    case 99900092:
    case 99900093:
    case 99900094:
    case 99900095:
    case 99900096:
    case 99900097:
    case 99900101:
    case 99900102:
    case 99900103:
    case 99900104:
    case 99900105:
    case 99900201:
    case 99900202:
    case 99900203:
    case 99900204:
    case 99900205:
        return 20;
    case 99900025:
    case 99900027:
    case 99900028:
    case 99900031:
    case 99900032:
    case 99900033:
    case 99900056:
    case 99900057:
    case 99900077:
    case 99900078:
    case 99900106:
    case 99900107:
    case 99900206:
    case 99900207:
    case 99900301:
    case 99900302:
    case 99900303:
    case 99900304:
    case 99900305:
    case 99900306:
    case 99900307:
        return 40;
    case 99900026:
    case 99900029:
    case 99900037:
    case 99900038:
    case 99900039:
    case 99900044:
    case 99900045:
    case 99900048:
    case 99900049:
    case 99900050:
    case 99900058:
    case 99900059:
    case 99900060:
    case 99900062:
    case 99900063:
    case 99900064:
    case 99900079:
    case 99900080:
    case 99900081:
    case 99900082:
    case 99900108:
    case 99900109:
    case 99900110:
    case 99900111:
    case 99900208:
    case 99900209:
    case 99900210:
    case 99900211:
    case 99900311:
    case 99900312:
    case 99900313:
    case 99900314:
    case 99900315:
    case 99900316:
    case 99900317:
    case 99900321:
    case 99900322:
    case 99900323:
    case 99900324:
    case 99900325:
    case 99900326:
    case 99900327:
    case 99900999:
        return 60;
    default:return 0;
    }
}
inline constexpr unsigned Colors=0x00ffffffu;
inline constexpr int Level(unsigned id,unsigned sockets){
    if((sockets&0xc0000000u)!=0x80000000u)return 0;
    int n=int(sockets>>24)&63;
    return n<=Cap(id)?n:0;
}
}
