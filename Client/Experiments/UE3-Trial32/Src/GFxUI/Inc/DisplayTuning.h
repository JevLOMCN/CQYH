#pragma once
namespace CQDisplay {
struct GlyphSettings { unsigned edge,slot,upload; };
inline GlyphSettings Glyphs(int x,int y){
    GlyphSettings result={1024,48,128};
    if(x>=3840 || y>=2160){result.edge=2048;result.slot=96;result.upload=256;}
    else if(x>=2560 || y>=1440){result.edge=2048;result.slot=72;result.upload=256;}
    return result;
}
template<class Mode> bool Before(const Mode& a,const Mode& b){
    return a.Height!=b.Height ? a.Height>b.Height : a.Width>b.Width;
}
// Exactly match dimensions, including element zero. Never round a window up past either limit.
template<class Modes> int Select(const Modes& modes,int x,int y){
    int best=-1;
    long long pixels=0;
    for(int i=0;i<(int)modes.size();++i){
        const int w=(int)modes[i].Width,h=(int)modes[i].Height;
        if(w==x && h==y)return i;
        if(w<1280 || h<720 || w>x || h>y)continue;
        const long long size=(long long)w*h;
        if(size>pixels){best=i;pixels=size;}
    }
    return best;
}
}
