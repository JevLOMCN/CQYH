Include("script/newai/sub_tree/sub_tree.lh")
LoadPackage("chat_def.pkg")
LoadPackage("global_config.pkg")
LoadPackage("data_manager.pkg")
LoadPackage("gameworld.pkg")
LoadPackage("role.pkg")
Include("script/stringtable/stringtable.lh")
Include("script/newai/sub_tree/sub_tree.lh")

local sign_indexvariable = 141;

local sign_reward_table = 
		{
			0,
			321,
			301,
			302,
			322,
			303,
			323,
			363,
		};

local collection_variable = 143;
local collection_reward = 373;
local collection_check_table = 
		{
			321,
			301,
			302,
			322,
			303,
			323,
		};

STR_EXTRA_EXP = 666525;
STR_CONFIRM_EXTRA_EXP_1 = 50081;
STR_CONFIRM_EXTRA_EXP_2 = 645206;
STR_NO_EXTRA_EXP = 645204;
STR_LEVEL_LIMIT = 645205;

ROLE_LEVEL_LIMIT = 10;

g_oGameWorld = CGameWorld:GetInstance();
LevelDataManager = CDataManager_ROLE_LEVEL_DATA_:GetInstance();


local WS_DOUBLE_EXP_GUIDE_VAR = 1247
function ws_free_extra_claim(owner)
    local role = g_oGameWorld:FindValidRole(get_ctx_role_id())
    if not role then return brvFail end
    local before = role:GetExtraExp()
    local result = call_bt_action(batRoleAddDailyExtraExp)
    if result and role:GetExtraExp() > before then
        role:SetVariable(WS_DOUBLE_EXP_GUIDE_VAR, 1)
    end
    return result and brvSuccess or brvFail
end

function show_result(owner)
	local roleid = get_ctx_role_id();
	local role = g_oGameWorld:FindValidRole(roleid);
	local level = role:GetLevel();

	local level_diff = g_oGameWorld:GetAverageLevel(role:GetServerGroup()) - level;
	if level_diff < 0 then
		level_diff = 0;
	end

	if level_diff <= 5 then
		local ret = call_bt_action(batRoleOpenDialog, STR_CONFIRM_EXTRA_EXP_1, 30000, 0, 0);
		if ret then
			return brvSuccess;
		else
			return brvFail;
		end
	else
		local level_data = LevelDataManager:GetData(level);
		local extra_exp =  level_data.m_nDailyExtraExp * (g_GWConfig.nLevelDiffExtraExpRate[level_diff] - RATE_MAX) / RATE_MAX;
--		print(g_oGameWorld:GetAverageLevel(role:GetServerGroup()));
--		print(level_data.m_nDailyExtraExp);
--		print("show_result "..level_diff.." "..extra_exp);
		local ret = call_bt_action(batRoleOpenDialog, STR_CONFIRM_EXTRA_EXP_2, 30000, level_diff, extra_exp);
		if ret then
			return brvSuccess;
		else
			return brvFail;
		end
	end

end


-- Paid reserve: independent of the free reward, once per server calendar day.
LoadPackage("item_bag.pkg")
LoadPackage("error_def.pkg")
LoadPackage("scene.pkg")
local WS_PAID_EXP_VAR = 1947
local WS_EXP_LIMIT = 2100000000
local function paid_role()
    return g_oGameWorld:FindValidRole(get_ctx_role_id())
end
local function paid_ready(role)
    if not role then return false end
    if role:GetLevel() < ROLE_LEVEL_LIMIT then
        call_bt_action(batRoleOpenDialog, STR_LEVEL_LIMIT, 30000)
        return false
    end
    local now = g_oGameWorld:GetGameTime()
    local last = role:GetVariable(WS_PAID_EXP_VAR)
    local tz = g_oGameWorld:GetTimeZone()
    if last > 0 and math.floor((last + tz) / 86400) >= math.floor((now + tz) / 86400) then
        role:GetScene():Say(role:GetObjID(), cltTvShow, "今天已经领取过金币双倍经验，请明天再来。")
        return false
    end
    local reward = role:GetLevel() * 15000
    local current = math.max(0, math.min(WS_EXP_LIMIT, role:GetExtraExp()))
    if reward > WS_EXP_LIMIT - current then
        role:GetScene():Say(role:GetObjID(), cltTvShow, "双倍经验储备空间不足，本次未扣金币。上限为21亿。")
        return false
    end
    return true
end
function ws_paid_extra_offer(owner)
    local role = paid_role()
    if not paid_ready(role) then return brvFail end
    call_bt_action(batRoleOpenDialog, 666597, 30000, role:GetLevel() * 15000, role:GetLevel() * 4500)
    return brvRunning
end
function ws_paid_extra_claim(owner)
    local role = paid_role()
    if not paid_ready(role) then return brvFail end
    local reward, cost = role:GetLevel() * 15000, role:GetLevel() * 4500
    if role:GetItemBag():SubMoney(MONEYTYPE_02, cost, MONEYLOG_BT_04, 0) ~= errSuccess then
        call_bt_action(batRoleOpenDialog, 666600, 30000, cost)
        return brvFail
    end
    local before = role:GetExtraExp()
    role:AddExtraExp(reward)
    if role:GetExtraExp() > before then role:SetVariable(WS_DOUBLE_EXP_GUIDE_VAR, 1) end
    role:SetVariable(WS_PAID_EXP_VAR, g_oGameWorld:GetGameTime())
    call_bt_action(batRoleOpenDialog, 666599, 30000, reward, cost)
    return brvSuccess
end

Include("script/newai/6798/main.uh")