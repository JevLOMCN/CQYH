# v84 first real team challenge — integration points

Candidate source is `source/ws_team_pve.cpp`, `source/ws_team_pve.h`, and `source/ws_team_pve_policy.h`. Add the two headers to gameworld includes, compile the new CPP and add its OBJ to the GS link. No Gate, Runtime, Native DLL, role ABI, player data edit, or protocol extension is needed.

Do not copy any full shared CPP from another candidate. Compile these shared objects from root's current combined source after the short insertions: **role.obj, scene.obj, npc.obj, item_bag.obj**. The new object is **ws_team_pve.obj**.

1. `object/role.cpp`: include `ws_team_pve.h`. In `CRole::InteractWithNpc`, before the existing `chapter_npc::InteractionText` block, use its same validated NPC/context setup:

```cpp
{
    std::string teamStorage;
    if (const auto* text = cqyh::team_pve::InteractionText(this, poNpc, teamStorage)) {
        memset(&m_InteractCtx, 0, sizeof(m_InteractCtx));
        m_dwInteractNpcID = poNpc->GetObjID();
        m_nInteractOption = 0;
        poNpc->Stand(FALSE);
        return CCliMessageHandler::GetInstance().DoOpenDialog(this, poNpc->GetObjID(), text);
    }
}
```

The text retains `<#Dft>` for ordinary 1576/1577 accept/complete controls. In `CRole::SelectOption`, before chapter selection:

```cpp
if (auto* npc = CGameWorld::GetInstance().FindNpc(GetInteractNpc());
    cqyh::team_pve::SelectOption(this, npc, nOption, nResult))
    return nResult;
```

Keep these gameworld calls inside `#ifndef _ROBOT`, like the existing chapter calls.

2. `scene/scene.cpp`: include `ws_team_pve.h`. Add adjacent to the corresponding Forest calls:

```cpp
cqyh::team_pve::RoleEntered(poRole, this); // CScene::AddRole, after ForestRoleEntered
cqyh::team_pve::SceneTick(this);           // after ForestSceneTick
cqyh::team_pve::SceneRemoved(this);        // after ForestSceneRemoved
```

3. `object/npc.cpp`: include `ws_team_pve.h`. In `CNpc::Die`, after the existing post-drop `ForestBossDied(this, poKiller)` call, add:

```cpp
cqyh::team_pve::NpcDied(this, poKiller, nParam);
```

This placement preserves the killed monster's ordinary drop processing. The helper rejects `cdrSuicide`, summoned/hosted NPCs, other maps/groups/templates, wrong party/session/instance, partial admission, duplicate NPC IDs and expired runs. Cleanup deaths cannot finish the objective.

4. `item/ws_catalog_item_bundles.h`: insert exactly this sorted row **before 2421**, preserving all other recipes:

```cpp
{2411, {Item(91127,20,true), Item(100001,1,true)}, 0, 0},
```

The current 2421 and 2431 rows already exist and stay unchanged. This makes all three actual reward choices usable. Do not give the unimplemented outer interaction box 2377.

5. Configuration: merge the single `dungeon73-row.json` row into the latest dungeon table, or use the append-only `payload/bin/commonconfig/setting/dungeon.txt` only if its baseline SHA still matches. Its old bytes are unchanged. No SCN/NPC combat field is patched. Keep next_quest's separate 4808 normal spawn and 1576/1577 original quest/reward candidates.

6. Reserve role variables 2046 (server calendar day) and 2047 (completed first-grade score). Both are inside the existing 2048-slot saved role array. The builder scans all exported client `vtRole` references, current GS direct variable APIs and current Lua APIs for explicit collisions. Current appearance slots end at 1975; first-wing/quest persistence uses 1956/1957 onward. Do not reuse the two new slots for another feature.

## Scope boundary

This is **the first real playable challenge**, using **map 73 / authored medium 1 / eleven stock 141x monsters**, without changing their combat values or normal drops. Green Activity27's Monday/Friday schedule and 20–55 level bounds are enforced. It requires a normal party with at least two members, the native party leader, all members at the real NPC, native MS-created private-copy admission, current role sessions, full real target deaths, and a successful real reward transaction. 1079 is set only at the final claim, never at accept/enter/kill or ordinary achievement claim.

It is not a reconstruction of all four original activities. Map80's public event waves, map76's tower stages, map36's guardian mission, higher grades and their probability rewards remain missing. **On Sunday this first challenge is legitimately closed; the other daily activity must be implemented before promising that 1577 is completable every day.** The unrelated 668001 trial rules are not used.

Native GUI and own-role live gameplay have not been run. The production object and the actual-source host fixture pass; root must integrate and normally deploy before any live acceptance.
