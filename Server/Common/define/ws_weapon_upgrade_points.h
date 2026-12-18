#pragma once
#include <array>
namespace cqyh { namespace weapon_points {
// Native ItemInfo v3 keeps its byte count. Legacy 0..7 values retain their
// meaning; bit7 opts into five independent 3-bit counters (total <=7).
using Points = std::array<int,5>; // physical, magic, tao, stabbing, archery
inline Points Decode(unsigned p,unsigned m,unsigned t,int id) {
    if(p&0x80)return {int(p&7),int(m&7),int(t&7),int((p>>3)&7),int((t>>3)&7)};
    Points v{0,int(m),int(t),0,0};v[id==99900061?3:id==99900074?4:0]=int(p);return v;
}
template<class Info> Points Get(const Info& v) {
    return Decode(v.m_byLevelupPhyPoint,v.m_byLevelupMagPoint,v.m_byLevelupTaoPoint,v.m_nTemplateID);
}
inline int Total(const Points& p){int n=0;for(int v:p)n+=v;return n;}
template<class Info> int Total(const Info& v){return Total(Get(v));}
template<class Info> bool Set(Info& v,const Points& p){
    for(int n:p)if(n<0||n>7)return false;
    if(Total(p)>7)return false;
    v.m_byLevelupPhyPoint=static_cast<unsigned char>(0x80|p[0]|(p[3]<<3));
    v.m_byLevelupMagPoint=static_cast<unsigned char>(p[1]);
    v.m_byLevelupTaoPoint=static_cast<unsigned char>(p[2]|(p[4]<<3));return true;
}
template<class Info> bool Increment(Info& v,int kind){
    if(kind<1||kind>5)return false;auto p=Get(v);if(Total(p)>=7)return false;
    ++p[kind-1];return Set(v,p);
}
// Existing escrow fields are persisted by both supported role loaders.
// Old untagged three-score escrows remain readable across this update.
inline int Escrow(int kind,int score){return 0x40000000|(kind<<24)|(score<0?0:score>0xffffff?0xffffff:score);}
inline bool Tagged(int value){return (value&0x40000000)!=0;}
inline int Kind(int value){return (value>>24)&7;}
inline int Score(int value){return value&0xffffff;}
}}
