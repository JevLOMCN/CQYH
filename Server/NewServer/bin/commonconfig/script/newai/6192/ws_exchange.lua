LoadPackage("error_def.pkg")
local function exchange(option)
    local role=CGameWorld:GetInstance():FindValidRole(get_ctx_role_id())
    if not role then return brvFail end
    local result=role:GetItemBag():ExchangeBichengItem(option)
    if result~=errSuccess then
        local message = result==errItemNotEnough and (option==51 and "幸运币不足，需要100个幸运币。" or "苍月锦不足，需要100个苍月锦。")
            or result==errItemBagFull and "请至少留出一个包裹空格，兑换材料未扣除。"
            or "当前无法兑换，请确认状态和与NPC的距离。"
        role:GetScene():Say(role:GetObjID(),cltTvShow,message)
        return brvFail
    end
    role:GetScene():Say(role:GetObjID(),cltTvShow,option==51 and "兑换成功，命运武器礼包已放入包裹，右键打开可获得本职业命运武器。" or "兑换成功，所选职业附件已放入包裹。")
    return brvSuccess
end
for _,option in ipairs({51,61,62,63,64,65,66,67,71,72,73,74,75,76,77,81,82,83,84,85,86,87}) do
    local selected=option
    _G["WsBichengExchange"..selected]=function(owner)return exchange(selected)end
end
