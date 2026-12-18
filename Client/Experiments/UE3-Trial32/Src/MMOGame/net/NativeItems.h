#pragma once
#include <string.h>
#include "g2c_message.h"
namespace CQNativeItems {
using namespace ExternalMessage;
inline UINT32 Record(const char* p,UINT32 left)
{
    if(!p || left<28 || (p[0]!=3 && p[0]!=4)) return 0;
    UINT32 flags=0;
    memcpy(&flags,p+24,4);
    if(flags&~0x7ffffu) return 0;
    // Identified, random x4, rune x6, luck, upgrade, sockets, soul x3, role and cost.
    static const UINT8 widths[]={1,2,2,2,2,2,2,2,2,2,2,1,6,4,4,4,4,4,4};
    UINT32 length=28;
    for(unsigned i=0;i<sizeof(widths);++i) if(flags&(1u<<i)) length+=widths[i];
    if(p[0]==4)
    {
        length+=2;
        if(length>left || (!p[length-1] && !p[length-2])) return 0;
    }
    return length<=left ? length : 0;
}
inline bool Equipped(UINT8 bag)
{
    return bag==CONSLOT_EQUIPPED || bag==CONSLOT_HERO_EQUIPPED;
}
inline bool Slot(UINT8 bag,UINT8 index)
{
    if(bag>=CONSLOT_COUNT) return false;
    if(Equipped(bag)) return index<16;
    if(bag==CONSLOT_BANK || bag==CONSLOT_RESOURCE) return index<216;
    return index<MAX_CONTAINER_SIZE[bag];
}
inline bool Rows(const char* p,UINT32 left,UINT32 count,bool inventory,UINT32 prefix=0)
{
    if(!p || count>255 || left>65535 || prefix>left && count) return false;
    UINT8 used[CONSLOT_COUNT][32]={};
    UINT64 ids[255];
    for(UINT32 i=0;i<count;++i)
    {
        if(left<prefix) return false;
        p+=prefix;left-=prefix;
        UINT32 n=Record(p,left);
        if(n==0) return false;
        if(inventory)
        {
            const UINT8 bag=UINT8(p[13]),slot=UINT8(p[14]);
            if(!Slot(bag,slot)) return false;
            UINT8& bits=used[bag][slot/8];
            const UINT8 bit=UINT8(1u<<(slot%8));
            if(bits&bit) return false;
            bits|=bit;
            memcpy(ids+i,p+1,8);
            if(ids[i]) for(UINT32 k=0;k<i;++k) if(ids[i]==ids[k]) return false;
        }
        p+=n;left-=n;
    }
    return left==0;
}
template<class T> inline bool Frame(const T* msg,UINT32 size)
{
    return msg && size>=sizeof(T) && size<=65535 && msg->wSize==size;
}
template<class T> inline bool One(const T* msg,UINT32 size,bool inventory=false)
{
    return Frame(msg,size) && Rows(reinterpret_cast<const char*>(msg)+sizeof(T),size-sizeof(T),1,inventory);
}
inline bool Bag(const G2C_SYNC_ITEM_BAG* msg,UINT32 size)
{
    return Frame(msg,size) && Rows(msg->acItems,size-sizeof(*msg),msg->byItemCount,true);
}
}
