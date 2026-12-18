LoadPackage("money_def.pkg");

-- Read the per-realm switch for each new character; absent means OFF.
-- Supports both bin and bin/gameserver working directories.
local function RoleFlagEnabled(name)
    for _, path in ipairs({name, "../"..name}) do
        local file = io.open(path, "r");
        if file then
            local value = file:read("*a");
            file:close();
            return value:match("^%s*1%s*$") ~= nil;
        end
    end
    return false;
end

function NewRoleTestModeEnabled()
    return RoleFlagEnabled("new-role-test-mode.flag")
end

function ApplyNewRoleTestGift(role)
    if RoleFlagEnabled("new-role-level55.flag") and role:GetLevel() < 55 then
        role:SetLevel(55)
    end
    if not NewRoleTestModeEnabled() then return end;
    local bag = role:GetItemBag();
    -- This is a new-character test seed, not gameplay income. AddMoney can
    -- report success after applying gain restrictions; initialize the balance
    -- using the already exported native setter and verify the actual wallet.
    local before = bag:GetMoney(MONEYTYPE_04);
    local target = math.max(before, 50000 * 100);
    local result = bag:SetMoney(MONEYTYPE_04, target);
    local after = bag:GetMoney(MONEYTYPE_04);
    bag:AddMoney(MONEYTYPE_02, 50000000, MONEYLOG_BIRTH, 0);
    local line = string.format("[NewRoleTestGift v2] yuanbao_type=%s before=%s target=%s after=%s set_result=%s gold=%s verified=%s",
        tostring(MONEYTYPE_04), tostring(before), tostring(target), tostring(after),
        tostring(result), tostring(bag:GetMoney(MONEYTYPE_02)), tostring(after == target));
    print(line);
    local log = io.open("new-role-test-gift.log", "a");
    if log then log:write(os.date("%Y-%m-%d %H:%M:%S "), line, "\n"); log:close(); end;
end
