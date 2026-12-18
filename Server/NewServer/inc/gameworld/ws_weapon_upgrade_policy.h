#pragma once
#include <array>
namespace cqyh { namespace weapon_upgrade {
// Two sets of six bag positions; 255 means an empty UI cell. Validate both
// sets before taking money, detaching the weapon or consuming any material.
inline bool Selection(const unsigned char* jewelry,const unsigned char* ore,std::array<bool,256>& selected) {
    selected.fill(false);if(!jewelry||!ore)return false;bool hasOre=false;
    for(unsigned group=0;group<2;++group)for(unsigned i=0;i<6;++i){
        const unsigned slot=(group?ore:jewelry)[i];if(slot==255)continue;
        if(selected[slot])return false;selected[slot]=true;if(group)hasOre=true;
    }
    return hasOre;
}
inline int Attribute(const std::array<long long,5>& totals,unsigned tieRoll) {
    long long best=totals[0];for(auto value:totals)if(value>best)best=value;
    int choices[5],count=0;for(int i=0;i<5;++i)if(totals[i]==best)choices[count++]=i+1;
    return choices[tieRoll%count];
}
inline int Attribute(int physical,int magic,int tao,unsigned tieRoll) {
    return Attribute({physical,magic,tao,-1,-1},tieRoll);
}
}}
