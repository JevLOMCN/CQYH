// WS client item_armor / cmi_019. Keep existing passive modifiers.
static int WsEquippedSkill(int id) {
    switch(id) {
    case 99900026: return 1044;
    case 99900029: return 2552;
    case 99900037: return 1045;
    case 99900038: return 3021;
    case 99900039: return 2553;
    case 99900044: return 3020;
    case 99900045: return 1044;
    case 99900048: return 1045;
    case 99900049: return 3021;
    case 99900050: return 2553;
    case 99900058: return 1543;
    case 99900059: return 1544;
    case 99900060: return 1544;
    case 99900062: return 1543;
    case 99900063: return 2552;
    case 99900064: return 3020;
    case 99900079: return 2053;
    case 99900080: return 2053;
    case 99900081: return 2054;
    case 99900082: return 2054;
    case 99900108: return 1216;
    case 99900109: return 1216;
    case 99900110: return 1217;
    case 99900111: return 1217;
    case 99900208: return 3219;
    case 99900209: return 3219;
    case 99900210: return 3220;
    case 99900211: return 3220;
    case 99900311: return 19500;
    case 99900312: return 19500;
    case 99900313: return 19500;
    case 99900314: return 19500;
    case 99900315: return 19500;
    case 99900316: return 19500;
    case 99900317: return 19500;
    case 99900321: return 19500;
    case 99900322: return 19500;
    case 99900323: return 19500;
    case 99900324: return 19500;
    case 99900325: return 19500;
    case 99900326: return 19500;
    case 99900327: return 19500;
    default: return 0;
    }
}

static bool WsTemporaryWeaponSkill(int id) {
    switch(id) {
    case 1044:
    case 1045:
    case 1216:
    case 1217:
    case 1543:
    case 1544:
    case 2053:
    case 2054:
    case 2552:
    case 2553:
    case 3020:
    case 3021:
    case 3219:
    case 3220:
    case 19500:
        return true;
    default: return false;
    }
}
