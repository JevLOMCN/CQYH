#pragma once
namespace cqyh::team_pve {
// Reference C_02 damage kind is omitted/default0=physical for these five
// exact activity templates. Keep the existing visual skill ID and native graph,
// but use physical attack AND physical defence in the native bullet copy.
constexpr bool PhysicalDamage(int npc,int spell) {
    if(npc==2391||npc==2392)return spell==3664;
    if(npc==2393)return spell==3786||spell==37860;
    if(npc==2394||npc==2395)return spell==3788||spell==37880;
    return false;
}
}
