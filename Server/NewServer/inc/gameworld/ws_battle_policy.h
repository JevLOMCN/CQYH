#pragma once
#include <array>
#include <cstdint>
#include <limits>

namespace cqyh { namespace battle {
struct Options {
    bool enabled{}, idleItem{}, loot{}, reserve{}, fightFirst{}, ownLoot{}, noSteal{}, valuableFirst{};
    unsigned range{}, idleSeconds{}, item{}, spell{}, lootRange{}, slots{}, secondarySpell{};
};
inline unsigned Read(const unsigned char* p, unsigned count) {
    unsigned value=0; for(unsigned i=0;i<count;++i)value|=unsigned(p[i])<<(8*i); return value;
}
inline bool Decode(const unsigned char* p,unsigned size,Options& result) {
    if(!p||size!=25||Read(p,2)!=265||p[2]>1)return false;
    Options v; v.enabled=p[2]!=0;
    if(!v.enabled){result=v;return true;}
    if(!p[3]||p[3]>100||p[4]>1||p[16]>1||p[17]>100||p[18]>1||p[20]>1||p[21]>1||p[22]>1||p[23]>1)return false;
    v.range=p[3];v.idleItem=p[4]!=0;v.idleSeconds=Read(p+5,2);v.item=Read(p+7,4);v.spell=Read(p+12,4);
    if(v.spell>65535||v.item>0x7fffffffu||(v.idleItem&&(!v.item||!v.idleSeconds||v.idleSeconds>32767)))return false;
    v.loot=p[16]!=0;v.lootRange=p[17];v.reserve=p[18]!=0;v.slots=p[19];v.fightFirst=p[20]!=0;
    v.ownLoot=p[21]!=0;v.noSteal=p[22]!=0;v.valuableFirst=p[23]!=0;result=v;return true;
}
// Current Shipping sender CCC090..CCC684: 26-byte bit-packed settings.
// Separate command900 is carried only by the owned new-client bridge, so old
// WS265/25 and WS267/282 keep their historical layouts.
inline bool DecodeCurrent(const unsigned char* p,unsigned size,Options& result) {
 if(!p||size!=26||Read(p,2)!=900)return false;
 Options v;const unsigned flags=p[2];v.enabled=(flags&1)!=0;
 if(!v.enabled){result=v;return true;}
 v.range=p[7]&63u;v.idleItem=(flags&2)!=0;v.idleSeconds=Read(p+8,2);
 v.item=Read(p+10,4);v.spell=Read(p+14,4);v.secondarySpell=Read(p+18,4);
 v.loot=(flags&8)!=0;v.lootRange=p[6]>>2;v.reserve=(flags&16)!=0;v.slots=p[3]>>2;
 v.fightFirst=(flags&128)!=0;v.noSteal=(flags&32)!=0;v.ownLoot=(p[3]&1)!=0;v.valuableFirst=(p[3]&2)!=0;
 if(!v.range||v.range>63||v.item>0x7fffffffu||v.spell>65535||v.secondarySpell>65535||
    (v.idleItem&&(!v.item||!v.idleSeconds||v.idleSeconds>32767)))return false;
 // Client-reported membership bits never confer a privilege. ConfigureBattle
 // still checks the server-owned entitlement/expiry on every activation.
 result=v;return true;
}
inline bool InRange(std::int64_t x,std::int64_t y,std::int64_t cx,std::int64_t cy,std::int64_t radius) {
    // Native grid ranges are Chebyshev, matching the WS square range selector.
    return x>=cx-radius&&x<=cx+radius&&y>=cy-radius&&y<=cy+radius;
}
// Include all regions intersecting the player's selected square. A region
// is only 16 cells wide, so a fixed 3x3 scan can miss a 20-cell target.
template<class Visit>
inline void VisitSquare(std::int64_t x,std::int64_t y,std::int64_t radius,
                        std::int64_t width,Visit visit) {
    const int x0=int((x-radius)/width),x1=int((x+radius)/width);
    const int y0=int((y-radius)/width),y1=int((y+radius)/width);
    for(int i=x0<0?0:x0;i<=x1;++i)
        for(int j=y0<0?0:y0;j<=y1;++j)visit(i,j);
}
// One horizontal, vertical or diagonal move costs one grid step. Keep the
// aggro/quality tiebreakers out of the comparison between the two categories.
inline int Steps(int dx,int dy){
    if(dx<0)dx=-dx;
    if(dy<0)dy=-dy;
    return dx>dy?dx:dy;
}
inline bool LootWins(const Options& o,int itemSteps,int enemySteps){
    return o.loot && itemSteps>=0 && (enemySteps<0 || itemSteps<enemySteps ||
        (itemSteps==enemySteps && !o.fightFirst));
}
inline bool CanLoot(bool money,unsigned freeSlots,const Options& o) {
    return money||(freeSlots>0&&(!o.reserve||freeSlots>o.slots));
}
// Fixed storage: unreachable targets never grow a map indefinitely.
struct Avoid {
    struct Entry {unsigned id{};int until{};};
    std::array<Entry,16> entries{};unsigned cursor{};
    bool Has(unsigned id,int frame)const {for(const auto& e:entries)if(e.id==id&&frame<e.until)return true;return false;}
    void Add(unsigned id,int until){if(!id)return;for(auto& e:entries)if(e.id==id){e.until=until;return;}entries[cursor++%entries.size()]={id,until};}
};
inline bool Prefer(std::int64_t score,unsigned id,std::int64_t best,unsigned bestId) {
    return score<best||(score==best&&(!bestId||id<bestId));
}
inline bool PreferLoot(bool prioritizeValuable,bool valuable,bool bestValuable,
                       std::int64_t score,unsigned id,std::int64_t best,unsigned bestId) {
    if(prioritizeValuable&&valuable!=bestValuable)return valuable;
    return Prefer(score,id,best,bestId);
}
}}
