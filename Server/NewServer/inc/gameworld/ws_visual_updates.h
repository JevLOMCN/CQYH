#pragma once
namespace cqyh::appearance {
struct VisualUpdates {
    struct Changes {bool wing{},costume{},restore{};} dirty;
    long long wingAfter{}, costumeAfter{}, wardrobeQueryAfter{}, wingQueryAfter{};
    void Costume(bool hadBody){dirty.costume=true;dirty.restore|=hadBody;}
    bool ClearCostume(bool hadBody){
        const bool restore=dirty.restore||hadBody;
        dirty.costume=dirty.restore=false;
        return restore;
    }
    Changes Take(long long now){
        Changes due{};
        if(dirty.wing && now>=wingAfter){
            due.wing=true;dirty.wing=false;wingAfter=now+250;
        }
        if(dirty.costume && now>=costumeAfter){
            due.costume=true;due.restore=ClearCostume(false);costumeAfter=now+250;
        }
        return due;
    }
    static bool Query(long long now,long long& after){
        if(now<after)return false;
        after=now+150;
        return true;
    }
    bool WardrobeQuery(long long now){return Query(now,wardrobeQueryAfter);}
    bool WingQuery(long long now){return Query(now,wingQueryAfter);}
};
}
