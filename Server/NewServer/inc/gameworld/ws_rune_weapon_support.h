#pragma once
namespace WsRuneWeaponSupport {
// Current Green client weapon eligibility (RuneClassType + CanRuneInherit +
// positive SecondRuneCostMax), checked against native EQUIP data at use time.
// This carries no invented craft/transfer tier or price.
inline int ClassOf(int id) { switch(id) {
case 99900022:return 0;
case 99900023:return 1;
case 99900024:return 4;
case 99900025:return 0;
case 99900026:return 0;
case 99900027:return 4;
case 99900028:return 1;
case 99900029:return 1;
case 99900030:return 0;
case 99900031:return 4;
case 99900032:return 0;
case 99900033:return 1;
case 99900037:return 0;
case 99900038:return 4;
case 99900039:return 1;
case 99900044:return 4;
case 99900045:return 0;
case 99900046:return 1;
case 99900047:return 4;
case 99900048:return 0;
case 99900049:return 4;
case 99900050:return 1;
case 99900055:return 2;
case 99900056:return 2;
case 99900057:return 2;
case 99900058:return 2;
case 99900059:return 2;
case 99900060:return 2;
case 99900061:return 2;
case 99900062:return 2;
case 99900063:return 1;
case 99900064:return 4;
case 99900074:return 3;
case 99900076:return 3;
case 99900077:return 3;
case 99900078:return 3;
case 99900079:return 3;
case 99900080:return 3;
case 99900081:return 3;
case 99900082:return 3;
case 99900091:return 0;
case 99900092:return 1;
case 99900093:return 4;
case 99900094:return 2;
case 99900095:return 3;
case 99900096:return 5;
case 99900097:return 6;
case 99900104:return 5;
case 99900105:return 5;
case 99900106:return 5;
case 99900107:return 5;
case 99900108:return 5;
case 99900109:return 5;
case 99900110:return 5;
case 99900111:return 5;
case 99900204:return 6;
case 99900205:return 6;
case 99900206:return 6;
case 99900207:return 6;
case 99900208:return 6;
case 99900209:return 6;
case 99900210:return 6;
case 99900211:return 6;
case 99900301:return 0;
case 99900302:return 4;
case 99900303:return 1;
case 99900304:return 2;
case 99900305:return 3;
case 99900306:return 5;
case 99900307:return 6;
case 99900311:return 0;
case 99900312:return 4;
case 99900313:return 1;
case 99900314:return 2;
case 99900315:return 3;
case 99900316:return 5;
case 99900317:return 6;
case 99900321:return 0;
case 99900322:return 4;
case 99900323:return 1;
case 99900324:return 2;
case 99900325:return 3;
case 99900326:return 5;
case 99900327:return 6;
default:return -1;
} }
inline bool Allows(int id,int roleClass,unsigned requireClassMask,unsigned secondRuneCostMax) {
    return roleClass>=0&&roleClass<7&&ClassOf(id)==roleClass&&
        (requireClassMask&(1u<<roleClass))!=0&&secondRuneCostMax>0;
}
}
