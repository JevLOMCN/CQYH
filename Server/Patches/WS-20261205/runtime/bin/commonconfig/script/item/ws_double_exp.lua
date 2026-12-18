-- 1700029: grant reserve, not ordinary level experience. Native item use
-- consumes exactly one unit only when this function returns errSuccess.
local EXTRA_EXP_LIMIT = 2100000000
function JingYan50W(item, role)
    if not role then return errItemCannotUse end
    local current = math.max(0, math.min(EXTRA_EXP_LIMIT, role:GetExtraExp()))
    if current > EXTRA_EXP_LIMIT - 500000 then
        role:GetScene():Say(role:GetObjID(), cltTvShow, "双倍经验储备空间不足50万，本次未消耗道具。上限为21亿。")
        return errItemCannotUse
    end
    role:AddExtraExp(500000)
    return errSuccess
end
