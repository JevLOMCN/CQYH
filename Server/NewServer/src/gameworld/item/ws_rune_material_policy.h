#pragma once

namespace WsRuneMaterialPolicy
{
    inline bool IsBoundStone(int id) { return id >= 21011 && id <= 21017; }
    // Native class IDs differ from the stone suffix (Taoist is class 4).
    inline int StoneClass(int id)
    {
        if (IsBoundStone(id)) id -= 10;
        switch (id) {
        case 21001: return 0; case 21002: return 1; case 21003: return 4;
        case 21004: return 2; case 21005: return 3; case 21006: return 5;
        case 21007: return 6; default: return -1;
        }
    }
    inline bool IsCounterFreeSorcererStone(int id) { return id == 21017; }
    inline bool IsSorcererStone(int id) { return StoneClass(id) == 6; }
    inline bool CountsTowardsSecondSlot(int id)
    { return StoneClass(id) >= 0; }
    // Match the WS bound-stone zero-fee UI; ordinary stones cost 10000.
    inline int RefinementSilverCost(int id, int normalCost)
    { return IsBoundStone(id) ? 0 : normalCost; }
}
