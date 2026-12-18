-- Both current and legacy boxes use the same seven-class, guaranteed +1..+7 path.
local weapons = {
    [clsWarrior]=99900030,[clsMage]=99900046,[clsTaoist]=99900047,
    [clsRogue]=99900061,[clsArcher]=99900074,[clsSpear]=99900104,[clsSorcerer]=99900204
}
function MingYunWuQi(item,role)
    if not item or not role then return errItemCannotUse end
    local id = weapons[role:GetClass()]
    if not id then return errItemCannotUse end
    return role:GetItemBag():AddDestinyWeapon(id,math.random(1,7))
end
DestinyWeapon = MingYunWuQi
