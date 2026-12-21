#pragma once
// Counts are not interchangeable: an open slot can have no allocated object.
namespace SlotCapacity {
inline INT Total(INT bag) {
    switch(bag) {
        case E_CONSLOT_BANK: return 3 * UCONST_MaxWarehouseSlotCount;
        case E_CONSLOT_RESOURCE: return UCONST_MaxBagResourceSlotTotalCount;
        case E_CONSLOT_DEFAULT: return UCONST_MaxBagSlotTotalCount;
        default: return 0;
    }
}
inline INT Open(UItemManager* items,INT bag) {
    if(!items || !items->CurCapacity.IsValidIndex(bag)) return -1;
    const INT open=items->CurCapacity(bag);
    return open>=0 && open<=Total(bag) ? open : -1;
}
inline INT Length(UItemManager* items,INT bag) {
    if(!items)return -1;
    switch(bag) {
        case E_CONSLOT_BANK: return items->BagBankList.Num();
        case E_CONSLOT_RESOURCE: return items->BagResourceList.Num();
        case E_CONSLOT_DEFAULT: return items->BagItemList.Num();
        default: return -1;
    }
}
inline UBOOL Addressable(UItemManager* items,INT bag,INT slot) {
    return slot>=0 && slot<Open(items,bag) && slot<Length(items,bag);
}
inline INT Local(INT slot,INT page,INT width) {
    if(page<0 || page>=3 || slot<0 || slot>=3*width || slot/width!=page)return -1;
    return slot%width;
}
inline void Report(UItemManager* items,INT bag) {
    const INT open=Open(items,bag),total=Total(bag),length=Length(items,bag);
    debugf(TEXT("[SlotCapacity] bag=%d total=%d open=%d locked=%d arrayNum=%d ready=%d"),
           bag,total,open,open<0?-1:total-open,length,open>=0 && length>=open);
}
}
