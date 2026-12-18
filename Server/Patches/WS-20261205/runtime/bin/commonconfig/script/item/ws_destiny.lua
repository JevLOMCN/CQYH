-- Both current and legacy boxes use the same seven-class, guaranteed +1..+7 path.
local weapons = {[0]=99900030,[1]=99900046,[2]=99900047,[3]=99900061,[4]=99900074,[5]=99900104,[6]=99900204}
function MingYunWuQi(item,role)
    if not item or not role then return errItemCannotUse end
    local id = weapons[role:GetClass()]
    if not id then return errItemCannotUse end
    return role:GetItemBag():AddDestinyWeapon(id,math.random(1,7))
end
DestinyWeapon = MingYunWuQi
