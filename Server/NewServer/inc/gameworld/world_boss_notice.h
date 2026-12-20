#pragma once
#ifndef _ROBOT
#include <deque>
#include <cstring>
#include "message_handler.h"
namespace cqyh::world_boss {
// Only successful scheduled spawns enqueue notices. Not a generic NPC spawn hook.
struct Notice { int id, scene; const char8_t* text; const char8_t* name; };
inline constexpr Notice notices[] = {
    {5101, 184, u8"【世界首领】贪婪魔王已在【皇室宝库】刷新，请勇士们前往讨伐！", u8"贪婪魔王"},
    {5287, 203, u8"【世界首领】触龙神已在【死亡峡谷六层】刷新，请勇士们前往讨伐！", u8"触龙神"},
    {5297, 164, u8"【世界首领】虹魔教主已在【虹魔教坛】刷新，请勇士们前往讨伐！", u8"虹魔教主"},
    {5278, 156, u8"【世界首领】沃玛教主已在【沃玛寺庙三层】刷新，请勇士们前往讨伐！", u8"沃玛教主"},
    {5301, 173, u8"【世界首领】祖玛教主已在【祖玛教主之家】刷新，请勇士们前往讨伐！", u8"祖玛教主"},
    {5306, 199, u8"【世界首领】赤月恶魔已在【赤月魔穴】刷新，请勇士们前往讨伐！", u8"赤月恶魔"},
    {5273, 55, u8"【世界首领】黄泉教主已在【骨魔洞五层】刷新，请勇士们前往讨伐！", u8"黄泉教主"},
    {5657, 66, u8"【世界首领】牛魔王已在【牛魔寺庙大厅】刷新，请勇士们前往讨伐！", u8"牛魔王"},
    {5283, 244, u8"【世界首领】魔龙教主已在【魔龙血域】刷新，请勇士们前往讨伐！", u8"魔龙教主"},
    {5751, 124, u8"【世界首领】石原恶魔已在【石原废墟】刷新，请勇士们前往讨伐！", u8"石原恶魔"},
    {2708, 123, u8"【世界首领】兽人大祭司已在【石原荒漠】刷新，请勇士们前往讨伐！", u8"兽人大祭司"},
    {2520, 110, u8"【世界首领】远古巨灵已在【远古禁域】刷新，请勇士们前往讨伐！", u8"远古巨灵"},
    {5148, 231, u8"【世界首领】魔龙树妖已在【魔龙城非安全区】刷新，请勇士们前往讨伐！", u8"魔龙树妖"},
    {2753, 119, u8"【世界首领】元素之心已在【元素王座】刷新，请勇士们前往讨伐！", u8"元素之心"},
    {2542, 115, u8"【世界首领】龙裔霸主已在【龙栖峰】刷新，请勇士们前往讨伐！", u8"龙裔霸主"},
    {2730, 126, u8"【世界首领】魔火龙已在【巨龙之巅】刷新，请勇士们前往讨伐！", u8"魔火龙"},
    {2791, 108, u8"【世界首领】血腹蛛魔已在【暗潮秘岛】刷新，请勇士们前往讨伐！", u8"血腹蛛魔"},
    {5761, 133, u8"【世界首领】巨兽魔王已在【巨兽大厅】刷新，请勇士们前往讨伐！", u8"巨兽魔王"},
    {5841, 136, u8"【世界首领】青甲大王已在【龙眠殿】刷新，请勇士们前往讨伐！", u8"青甲大王"},
    {5842, 230, u8"【世界首领】邪龙太子已在【龙眠祭祀场】刷新，请勇士们前往讨伐！", u8"邪龙太子"},
    {2967, 134, u8"【世界首领】赤月魔尊已在【精神极境】刷新，请勇士们前往讨伐！", u8"赤月魔尊"},
    {2788, 106, u8"【世界首领】千年树妖·鲜血已在【嚎哭密林】刷新，请勇士们前往讨伐！", u8"千年树妖·鲜血"},
    {2789, 106, u8"【世界首领】千年树妖·凋零已在【嚎哭密林】刷新，请勇士们前往讨伐！", u8"千年树妖·凋零"},
};
inline const Notice* Find(int id,int scene) {
    for(const auto& entry:notices)if(entry.id==id&&entry.scene==scene)return &entry;
    return nullptr;
}
struct PendingNotice { const Notice* notice; unsigned int npc; };
inline std::deque<PendingNotice> pending;
inline void Announce(int id, int scene, unsigned int npc) {
    if(const auto* entry=Find(id,scene))pending.push_back({entry,npc});
}
// Both producers and the one-second consumer run on the game-world thread.
inline void TickNotices() {
    static int cooldown=0;
    if(cooldown>0) { --cooldown; return; }
    if(pending.empty()) return;
    const auto event=pending.front();
    pending.pop_front();
    const auto* text=reinterpret_cast<const char*>(event.notice->text);
    const auto sent=CCliMessageHandler::GetInstance().DoMSChatMessage(
        CHAT_SYSTEM_ID,"",cctServer,cltLighting,0,FALSE,text,static_cast<int>(std::strlen(text)+1));
    INF("[WorldBoss] notice template=%d scene=%d npc=%u sent=%d",
        event.notice->id,event.notice->scene,event.npc,int(sent));
    cooldown=4;
}
}
#endif
