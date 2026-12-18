Include("script/include/command_table.lua");

MAX_ECHO_COUNT = 20

help = {};

function command_help(command)
	for k,v in ipairs(gm[command]) do
		if type(v) == 'string' then
			echo(v);
		end
	end
end

function gm_help(command, ...)
	if command then
		command = string.lower(command);
		if help[command] == command_help then
			help[command](command);
		elseif help[command] then
			help[command](...);
		else
			echo('错误的帮助指令参数');
		end
	else
		echo('输入.help list查看所有GM指令列表');
		echo('输入.help command查看具体指令的帮助');
		echo('帮助信息中，[]包含的是可选参数，{}包含的参数支持help指令');
		echo('{}中的参数，后可以再跟一个参数，可以是ID或名字，名字支持模糊匹配');
		echo('例如.help quest 师门，可以列出所有任务名中包含师门的任务');
	end
end

--function help.list(role_id)
--	for k,v in pairs(gm) do
--		if v[3] then
--			echo(role_id, v[3]);
--		else
--			echo(role_id, k);
--		end
--	end
--end

function help.list()
	for k,v in pairs(gm) do
		if v[2] then
			echo(v[4]);
		else
			echo(k);
		end
	end
end


function help.jump_point()
	echo('jump point table:');
	for k, v in pairs(jump_table) do
		echo(v.name..' : '..k);
	end
end;

function help.teleport_id(id)
	local scene = TargetRole:GetScene();
	local staticData = scene:GetStaticData();
	for i = 1, MAX_TELEPORT_POINT_PER_SCENE-1 do
		local teleport = staticData:FindTeleportPoint(i);
		if teleport and (id == nil or id == i) then
			echo('teleport_id '..i..' : from ('..
				math.floor(teleport.SrcSceneX/POINT_PER_CM)..', '..
				math.floor(teleport.SrcSceneY/POINT_PER_CM)..', '..
				math.floor(teleport.SrcSceneZ/POINT_PER_CM)..') to ('..
				math.floor(teleport.TargetSceneX/POINT_PER_CM)..', '..
				math.floor(teleport.TargetSceneY/POINT_PER_CM)..', '..
				math.floor(teleport.TargetSceneZ/POINT_PER_CM)..') ');
		end
	end
end;

function help.bt_action()
	echo('bt action enum : ');
	for k,v in pairs(_G) do
		if string.sub(k, 1, 3) == 'bat' then
			echo(k..' : '..v);
		end
	end
end

function help.quality()
	echo('npc quality enum : ');
	for k,v in pairs(_G) do
		if string.sub(k, 1, 2) == 'nq' then
			echo(k..' : '..v);
		end
	end
end

function help.money()
	echo('money type enum : ');
	for k,v in pairs(_G) do
		if string.sub(k, 1, 9) == 'MONEYTYPE' then
			echo(k..' : '..v);
		end
	end
end

function help.pkmode()
	echo('pk mode enum : ');
	for k,v in pairs(_G) do
		if string.sub(k, 1, 3) == 'rpm' then
			echo(k..' : '..v);
		end
	end
end

function help.weather()
	echo('weather enum : ');
	for k,v in pairs(_G) do
		if string.sub(k, 1, 3) == 'swt' then
			echo(k..' : '..v);
		end
	end
end

function help.hero_ai()
	echo('hero ai enum : ');
	for k,v in pairs(_G) do
		if string.sub(k, 1, 3) == 'hat' then
			echo(k..' : '..v);
		end
	end
end

function help.object()
	local module_list = {};
	for k,v in pairs(gm) do
		for kk,vv in ipairs(v) do
			if type(vv) == 'string' then
				print(vv);
				local name = string.match(vv, '%s*{[_%w]+}%s*');
				if name and not module_list[name] then
					echo(name);
					module_list[name] = 1;
				end
			end
		end
	end
end

function help.quest(condition)
	print("quest begin");
	local count = 0;
	local data = CDataManager_QUEST_DATA_:GetInstance():GetFirstData();
	while data do
		print("quest: "..data.szName);
		local need = false;
		if condition == nil then
			need = true
		elseif type(condition) == 'number' then
			if data.nQuestID == condition then
				need = true
			end
		elseif type(condition) == 'string' then
			if string.find(data.szName, condition) then
				need = true
			end
		end
		if need then
			echo('ID:'..data.nQuestID..' 名称:'..data.szName);
			count = count + 1;
			if count > MAX_ECHO_COUNT then
				return
			end
		end
		data = CDataManager_QUEST_DATA_:GetInstance():GetNextData();
	end
end

function help.item(condition)
	local count = 0;
	local data = CDataManager_ITEM_DATA_:GetInstance():GetFirstData();
	while data do
		local need = false;
		if condition == nil then
			need = true
		elseif type(condition) == 'number' then
			if data.m_nTemplateID == condition then
				need = true
			end
		elseif type(condition) == 'string' then
			if string.find(data.m_szName, condition) then
				need = true
			end
		end
		if need then
			echo('ID:'..data.m_nTemplateID..' 名称:'..data.m_szName);
			count = count + 1;
			if count > MAX_ECHO_COUNT then
				return
			end
		end
		data = CDataManager_ITEM_DATA_:GetInstance():GetNextData();
	end

	data = CDataManager_EQUIP_DATA_:GetInstance():GetFirstData();
	while data do
		local need = false;
		if condition == nil then
			need = true
		elseif type(condition) == 'number' then
			if data.m_nTemplateID == condition then
				need = true
			end
		elseif type(condition) == 'string' then
			if string.find(data.m_szName, condition) then
				need = true
			end
		end
		if need then
			echo('ID:'..data.m_nTemplateID..' 名称:'..data.m_szName);
			count = count + 1;
			if count > MAX_ECHO_COUNT then
				return
			end
		end
		data = CDataManager_EQUIP_DATA_:GetInstance():GetNextData();
	end

end

function help.doodad(condition)
	local count = 0;
	local data = CDataManager_DOODAD_DATA_:GetInstance():GetFirstData();
	while data do
		local need = false;
		if condition == nil then
			need = true
		elseif type(condition) == 'number' then
			if data.nTemplateID == condition then
				need = true
			end
		elseif type(condition) == 'string' then
			if string.find(data.szName, condition) then
				need = true
			end
		end
		if need then
			echo('ID:'..data.nTemplateID..' 名称:'..data.szName);
			count = count + 1;
			if count > MAX_ECHO_COUNT then
				return
			end
		end
		data = CDataManager_DOODAD_DATA_:GetInstance():GetNextData();
	end
end


function help.npc(condition)
	local count = 0;
	local data = CDataManager_NPC_DATA_:GetInstance():GetFirstData();
	while data do
		local need = false;
		if condition == nil then
			need = true
		elseif type(condition) == 'number' then
			if data.nTemplateID == condition then
				need = true
			end
		elseif type(condition) == 'string' then
			if string.find(data.szName, condition) then
				need = true
			end
		end
		if need then
			echo('ID:'..data.nTemplateID..' 名称:'..data.szName);
			count = count + 1;
			if count > MAX_ECHO_COUNT then
				return
			end
		end
		data = CDataManager_NPC_DATA_:GetInstance():GetNextData();
	end
end

function help.spell(condition)
	local count = 0;
	local data = CDataManager_SPELL_ENTRY_:GetInstance():GetFirstData();
	while data do
		local need = false;
		if condition == nil then
			need = true
		elseif type(condition) == 'number' then
			if data.m_nID == condition then
				need = true
			end
		elseif type(condition) == 'string' then
			echo('暂不支持技能名查找，等李星佳修改代码');
			return
		end
		if need then
			echo('ID:'..data.m_nID..' 名称: N/A');
			count = count + 1;
			if count > MAX_ECHO_COUNT then
				return
			end
		end
		data = CDataManager_SPELL_ENTRY_:GetInstance():GetNextData();
	end
end


command_cache = {};

--function OnNewGMCommand(command)
--	print("command: "..command);
--	if command_cache[command] then
--		local f = command_cache[command];
--		echo(command);
--		f();
--		return true;
--	else
--		local f, msg = loadstring(command);
--		if f then
--			echo(command);
--			command_cache[command] = f;
--			f();
--			return true;
--		elseif msg then
--			echo('错误的GM指令 '..msg);
--		end
--	end

--	return false;
--end

function GiveAllSkill()
		local class = TargetRole:GetClass();
		-- Explicit player skills only; numeric ranges also contain hidden child spells.
		local skills = {
			[clsWarrior]={1031,1032,1033,1034,1035,1036,1037,1038,1049,1050},
			[clsMage]={2531,2532,2533,2534,2535,2536,2537,2538,2539,2540,2541,2544,2545,2546,2547,2549,2550,2557,2558,2559},
			[clsTaoist]={3001,3002,3003,3004,3005,3006,3007,3008,3009,3010,3011,3012,3014,3015,3018,3024,3025,3027},
			[clsRogue]={1531,1532,1533,1534,1535,1536,1537,1538,1539,1541,1542,1545,1546,1547,1548},
			[clsArcher]={2041,2042,2043,2044,2045,2046,2048,2049,2050,2051,2052,2056,2057,2058},
			[clsSpear]={1201,1202,1203,1204,1205,1206,1207,1208,1209,1210,1211,1212,1213,1214,1218},
			[clsSorcerer]={3200,3201,3202,3203,3204,3205,3206,3207,3208,3209,3210,3211,3212,3213,3214,3215,3216}
		};
		local list = skills[class];
		if not list then return false end
		local count = 0;
		for _, id in ipairs(list) do
			local result = TargetRole:GmLearnSpell(id, 0);
			if result == errSuccess then count = count + 1 end
		end
		echo('已学习技能: '..count);
		return true;
end

function OnNewGMCommand(command)
    if type(command) ~= "string" then
        echo("错误的GM指令：指令必须是文本");
        return false;
    end
    local f = command_cache[command];
    if not f then
        local message;
        f, message = loadstring(command);
        if not f then
            echo("错误的GM指令："..tostring(message));
            return false;
        end
        command_cache[command] = f;
    end
    local ok, result = pcall(f);
    if not ok then
        echo("GM指令执行失败，请检查参数："..tostring(result));
        return false;
    end
    return result ~= false;
end

function OnRunScript(command)
    if type(command) ~= "string" then return false end
    local f, message = loadstring(command);
    if not f then
        print("脚本语法错误："..tostring(message));
        return false;
    end
    local ok, result = pcall(f);
    if not ok then
        print("脚本执行失败："..tostring(result));
        return false;
    end
    return result ~= false;
end

--- register help strings
for k,v in pairs(gm) do
	help[k] = command_help;
end
