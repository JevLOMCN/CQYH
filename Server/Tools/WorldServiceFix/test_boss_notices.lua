-- Run the actual activity/main.lua under offline timer/chat stubs first.
-- No game connection, spawn request, account or player data is used.
local function epoch(t)
    return os.time({year=tonumber(t.year),month=tonumber(t.month),day=tonumber(t.day),
        hour=tonumber(t.hour),min=tonumber(t.min),sec=tonumber(t.sec)})
end
local expected_slots, expected_notices, bosses = 0, 0, {};
for i,row in ipairs(SPAWN_NPC) do
    if not row.closed and row.time ~= '0' then
        expected_slots = expected_slots + 1;
        for _,id in ipairs(row.npc) do bosses[id]=true; end
        local spawn = assert(registrations['spawn_npc_'..i]);
        for _,lead in ipairs({30,10}) do
            local key='boss_notice_'..i..'_'..lead;
            local notice=assert(registrations[key],key);
            assert(registration_counts[key]==1,'duplicate notice: '..key);
            assert(epoch(spawn)-epoch(notice)==lead*60,'wrong date/lead: '..key);
            assert(tonumber(notice.interval)==tonumber(spawn.interval),'wrong period');
            assert(tonumber(notice.maxcount)==tonumber(spawn.maxcount),'wrong lifetime');
            local before=#messages;
            assert(type(_G[key])=='function');_G[key]();
            assert(#messages==before+1,'notice must broadcast exactly once');
            local text=messages[#messages];
            assert(string.find(text,lead..'分钟后',1,true),'closure captured wrong lead');
            assert(string.find(text,'仍存活时不重复刷新',1,true),'missing alive condition');
            if row.npc[1]==5273 then
                assert(string.find(text,'黄泉教主',1,true) and string.find(text,'骨魔洞五层',1,true));
                assert(notice.hour==23 and notice.day==6,'hourly notice must cross midnight');
                assert(notice.min==(lead==30 and 35 or 55));
            end
            expected_notices=expected_notices+1;
        end
    else
        assert(not registrations['boss_notice_'..i..'_30']);
        assert(not registrations['boss_notice_'..i..'_10']);
    end
end
local actual=0;
for name,_ in pairs(registrations) do
    if string.match(name,'^boss_notice_') then actual=actual+1; end
end
local distinct=0;for _ in pairs(bosses) do distinct=distinct+1;end
assert(expected_slots==30 and expected_notices==60 and actual==60 and distinct==13);
for _,name in ipairs({'spawn_cl_hm_wm','spawn_cl_hm_wm_2','spawn_zm','spawn_zm_2',
    'spawn_cyem','spawn_cyem_2','spawn_hq_nm','spawn_hq_nm_2','spawn_mljz','spawn_mljz2',
    'spawn_lyem','spawn_lyem2','spawn_treasure_boss'}) do
    assert(not registrations[name],'legacy notice remains active: '..name);
end
io.write('PASS: 30 actual spawn slots / 60 notice callbacks / 13 leaders; dates, midnight, periods, texts and legacy de-duplication\n');
