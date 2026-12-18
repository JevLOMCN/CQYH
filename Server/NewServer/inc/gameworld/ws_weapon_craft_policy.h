#pragma once
namespace cqyh::weapon_craft {
struct Rule { int cls=-1,tier=0,stone=0; };
inline Rule Find(int id) { switch(id) {
case 99900022: return {0,1,21001};
case 99900030: return {0,2,21001};
case 99900025: return {0,3,21001};
case 99900032: return {0,4,21001};
case 99900026: return {0,5,21001};
case 99900037: return {0,6,21001};
case 99900048: return {0,7,21001};
case 99900023: return {1,1,21002};
case 99900046: return {1,2,21002};
case 99900028: return {1,3,21002};
case 99900033: return {1,4,21002};
case 99900029: return {1,5,21002};
case 99900039: return {1,6,21002};
case 99900050: return {1,7,21002};
case 99900024: return {4,1,21003};
case 99900047: return {4,2,21003};
case 99900027: return {4,3,21003};
case 99900031: return {4,4,21003};
case 99900044: return {4,5,21003};
case 99900038: return {4,6,21003};
case 99900049: return {4,7,21003};
case 99900055: return {2,1,21004};
case 99900061: return {2,2,21004};
case 99900056: return {2,3,21004};
case 99900057: return {2,4,21004};
case 99900058: return {2,5,21004};
case 99900081: return {2,6,21004};
case 99900082: return {2,7,21004};
case 99900076: return {3,1,21005};
case 99900074: return {3,2,21005};
case 99900077: return {3,3,21005};
case 99900078: return {3,4,21005};
case 99900079: return {3,5,21005};
case 99900059: return {3,6,21005};
case 99900060: return {3,7,21005};
case 99900105: return {5,1,21006};
case 99900104: return {5,2,21006};
case 99900106: return {5,3,21006};
case 99900107: return {5,4,21006};
case 99900108: return {5,5,21006};
case 99900110: return {5,6,21006};
case 99900111: return {5,7,21006};
case 99900205: return {6,1,21007};
case 99900204: return {6,2,21007};
case 99900206: return {6,3,21007};
case 99900207: return {6,4,21007};
case 99900208: return {6,5,21007};
case 99900210: return {6,6,21007};
case 99900211: return {6,7,21007};
default:return {}; } }
inline int SocketCost(int tier,int hole){return tier*(hole+1)*10;}
inline int TransferStones(int tier){return tier*1500;}
inline int TransferGold(int tier){return tier*10000000;}
}
