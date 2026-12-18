-- 80021: per ten thousand, indexed by current luck 0..6.
local seniorOilRates = {7000,6000,5000,4000,3000,2000,1000}
function OnUseSeniorIncreaseLuck(item, role)
    if not role or not item then return errItemCannotUse end
    local bag = role:GetItemBag()
    local weapon = bag:GetItem(CONSLOT_EQUIPPED, NES_MAIN_HAND)
    if not weapon then
        role:GetScene():Say(role:GetObjID(),cltTvShow,"请先装备武器。")
        return errItemCannotUse
    end
    local luck = weapon.m_iteminfo.m_byLuck
    if luck >= 7 then
        role:GetScene():Say(role:GetObjID(),cltTvShow,"武器幸运已达上限，本次未消耗高级祝福油。")
        return errItemMaxLuck
    end
    local success = luck < 0 or math.random(10000) <= seniorOilRates[luck+1]
    bag:IncreaseWeaponLuck(success and 1 or 0)
    return errSuccess
end
