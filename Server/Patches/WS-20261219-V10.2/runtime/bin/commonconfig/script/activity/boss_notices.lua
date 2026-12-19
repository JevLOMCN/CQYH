-- One source of timing: notices are derived from the actual SPAWN_NPC row.
-- Names are presentation only; changing a spawn time/period moves both notices.
local boss_names = {
    [5101] = "贪婪魔王", [5287] = "触龙神", [5297] = "虹魔教主",
    [5278] = "沃玛教主", [5301] = "祖玛教主", [5306] = "赤月恶魔",
    [5273] = "黄泉教主", [5657] = "牛魔王", [5283] = "魔龙教主",
    [5751] = "石原恶魔", [2708] = "兽人大祭司", [2520] = "远古巨灵",
    [5148] = "魔龙树妖",
};
local map_names = {
    [184] = "皇室宝库", [203] = "死亡峡谷六层", [164] = "虹魔教坛",
    [156] = "沃玛寺庙三层", [173] = "祖玛教主之家", [199] = "赤月魔穴",
    [55] = "骨魔洞五层", [66] = "牛魔寺庙大厅", [244] = "魔龙血域",
    [124] = "石原废墟", [123] = "石原荒漠", [110] = "远古禁域",
    [231] = "魔龙城非安全区",
};

-- Reserve the full daily cycle so hourly warnings cannot collide with
-- daily ones (including the previous day at midnight). Never move a spawn.
local used = {}
local function slot(second, interval, reserve)
    local first = second % interval
    for at=first,86399,interval do
        if not reserve and used[at] then return false end
        if reserve then used[at]=true end
    end
    return true
end
-- Thursday faction-tree previews and spawn (20:55 default).
for _, minute in ipairs({25,45,55}) do used[20*3600+minute*60]=true end
for _, row in ipairs(SPAWN_NPC) do
    if not row.closed and row.time ~= '0' then
        local h,m,s,i = string.match(row.time, "%s+(%d+):(%d+):(%d+)%s+(%d+)")
        if h then slot(tonumber(h)*3600+tonumber(m)*60+tonumber(s),tonumber(i),true) end
    end
end
local function reserve_preview(hour,minute,second,lead,interval)
    local target=tonumber(hour)*3600+tonumber(minute)*60+tonumber(second)-lead*60
    for shift=0,56,8 do
        if slot(target-shift,interval,false) then
            slot(target-shift,interval,true)
            return shift
        end
    end
    error("Boss preview minute full")
end
local function notice_callback(name, destination, minutes, shift)

    return function()
        local clock=os.date("%H:%M", os.time()+minutes*60+shift)
        say(cctServer, cltLighting, string.format(
            "【%s】预计于%s在【%s】刷新，首领仍存活时不重复刷新。",
            name, clock, destination));
    end
end

function RegisterBossSpawnNotices(index, entry, year, month, day, hour, minute, second, interval, count)
    if entry.closed or entry.time == '0' then return 0; end
    local names, maps, seen_names, seen_maps = {}, {}, {}, {};
    if entry.notice_name then
        names[1] = entry.notice_name;
    else
        for _, id in ipairs(entry.npc) do
            local name = boss_names[id];
            if not name then return 0; end -- ordinary NPCs have no boss notices
            if not seen_names[name] then names[#names + 1] = name; seen_names[name] = true; end
        end
    end
    if entry.notice_map then
        maps[1] = entry.notice_map;
    else
        for _, pos in ipairs(entry.pos) do
            local name = map_names[pos.scene];
            assert(name, "Boss notice requires a map display name");
            if not seen_maps[name] then maps[#maps + 1] = name; seen_maps[name] = true; end
        end
    end
    assert(#names > 0 and #maps > 0, "Boss notice has no display target");
    local spawn_time = os.time({ year=tonumber(year), month=tonumber(month), day=tonumber(day),
        hour=tonumber(hour), min=tonumber(minute), sec=tonumber(second) });
    assert(spawn_time and tonumber(interval) > 0 and tonumber(count) > 0, "Invalid boss notice schedule");
    for _, lead in ipairs({30, 10}) do
        local shift = reserve_preview(hour,minute,second,lead,tonumber(interval))
        local when = os.date("*t", spawn_time - lead * 60 - shift);
        local callback = "boss_notice_" .. index .. "_" .. lead;
        _G[callback] = notice_callback(table.concat(names, "或"), table.concat(maps, "或"), lead, shift);
        register_timer({ year=when.year, month=when.month, day=when.day, hour=when.hour,
            min=when.min, sec=when.sec, interval=tonumber(interval), maxcount=tonumber(count) }, callback);
    end
    return 2;
end
