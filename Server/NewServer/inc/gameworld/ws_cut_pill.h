#pragma once
#include "scene_def.h"
#include "variable_def.h"
#include <climits>
namespace cqyh::cut_pill {
// Remaining online simulation frames in the existing persistent role variables.
// The neighbouring 1919 is exclusively the permanent boss reward.
inline constexpr int Slot=1918, ItemId=1501900, Bonus=15, Duration=30*60*GAME_FPS;
static_assert(Slot<MAX_ROLE_VARIABLE_COUNT);
constexpr int Extend(int left) { return left>=0 && left<=INT_MAX-Duration ? left+Duration : 0; }
constexpr int Seconds(int left) { return left>0 ? 1+(left-1)/GAME_FPS : 0; }
constexpr int Extra(int left) { return left>0 ? Bonus : 0; }
constexpr bool Tick(int& left) { return left>0 && --left==0; }
}
#if !defined(_ROBOT) && !defined(WS_CUT_PILL_UNIT)
#include "role.h"
#include "chat_def.h"
#include "message_handler.h"
namespace cqyh::cut_pill {
inline void Notify(CRole* role, int left) {
    char text[192]{};
    const int seconds=Seconds(left);
    if(seconds)
        snprintf(text,sizeof(text),reinterpret_cast<const char*>(u8"<FONT COLOR='#D58AFF'>当前切割灵丹累计时长%d小时%02d分%02d秒</FONT>"),
            seconds/3600,seconds/60%60,seconds%60);
    else
        snprintf(text,sizeof(text),"%s",reinterpret_cast<const char*>(u8"<FONT COLOR='#D58AFF'>切割效果已经消失</FONT>"));
    CCliMessageHandler::GetInstance().DoChatMessage(role->GetSessionID(),"",CHAT_SYSTEM_ID,
        role->GetObjID(),cltNormal,text,static_cast<INT32>(strlen(text)+1));
}
}
#endif
