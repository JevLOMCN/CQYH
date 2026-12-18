#include "ws_visual_updates.h"
#include <cassert>
#include <cstdio>
using cqyh::appearance::VisualUpdates;
int main(){
    VisualUpdates first,second;
    int wings=0,parts=0,queries=0,wingId=0,partId=0;
    for(int i=0;i<1000;++i){
        if(i%10==0 && i<260)first.dirty.wing=true;
        if(i%10==0 && i<330)first.Costume(i==40);
        auto p=first.Take(i);
        if(p.wing){++wings;wingId=i/10>=25?26:i/10+1;}
        if(p.costume){++parts;partId=i/10>=32?33:i/10+1;}
        if(i==250)assert(p.restore);
        if(i==20){
            second.Costume(false);auto other=second.Take(i);
            assert(other.costume&&!other.restore&&!other.wing);
        }
        if(first.WardrobeQuery(i))++queries;
    }
    assert(wings==2 && parts==3 && queries==7 && wingId==26 && partId==33);
    assert(first.WingQuery(901)&&!first.WingQuery(902));
    assert(second.WardrobeQuery(902));
    first.Costume(true);
    assert(first.ClearCostume(false)&&!first.Take(1500).costume);
    first.dirty.wing=true;assert(first.Take(1600).wing);
    first.dirty.wing=true;assert(!first.Take(1601).wing);
    assert(first.Take(1900).wing&&!first.Take(2200).wing);
    printf("PASS visual batches: wings %d wardrobe %d queries %d\\n",wings,parts,queries);
}
