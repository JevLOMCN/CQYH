#pragma once
#include <wchar.h>
namespace CQArchivePath {
inline const wchar_t* Leaf(const wchar_t* path){
    const wchar_t* leaf=path;
    for(const wchar_t* p=path;*p;++p)if(*p==L'/'||*p==L'\\')leaf=p+1;
    return leaf;
}
inline bool Accept(const wchar_t* path){
    if(!path)return false;
    const wchar_t* leaf=Leaf(path);
    if(wcslen(leaf)!=9||_wcsicmp(leaf+5,L".pak"))return false;
    if(!_wcsnicmp(leaf,L"_DRN_",5))return true;
    for(int i=0;i<5;i++)if(leaf[i]<L'0'||leaf[i]>L'9')return false;
    return true;
}
inline bool NamedAsset(const wchar_t* path){
    if(!path)return false;
    const wchar_t* leaf=Leaf(path);
    const wchar_t* folder=(*leaf==L'w'||*leaf==L'W')?L"02_characters\\wings\\":L"02_characters\\encode\\ys\\";
    const size_t length=wcslen(folder);
    if(size_t(leaf-path)<length)return false;
    const wchar_t* start=leaf-length;
    if(start!=path&&start[-1]!=L'/'&&start[-1]!=L'\\')return false;
    for(size_t i=0;i<length;i++){
        wchar_t ch=start[i];
        if(ch==L'/')ch=L'\\';
        if(ch>=L'A'&&ch<=L'Z')ch+=32;
        if(ch!=folder[i])return false;
    }
    static const wchar_t* const names[]={
#include "AssetRoutes.inc"
    };
    size_t lo=0,hi=sizeof(names)/sizeof(names[0]);
    while(lo<hi){
        size_t mid=lo+(hi-lo)/2;
        int order=_wcsicmp(leaf,names[mid]);
        if(!order)return true;
        if(order<0)hi=mid;else lo=mid+1;
    }
    return false;
}
inline unsigned Bucket(const wchar_t* path){
    if(!path)return 5;
    const wchar_t* leaf=Leaf(path);
    const wchar_t* ext=wcsrchr(leaf,L'.');
    if(!ext||(_wcsicmp(ext,L".txt")&&_wcsicmp(ext,L".ini")&&
        (_wcsicmp(ext,L".upk")||!NamedAsset(path))))return 5;
    unsigned sum=0;
    for(;*leaf;++leaf)sum+=(*leaf>=L'A'&&*leaf<=L'Z')?*leaf+32:*leaf;
    return sum%5;
}
inline const unsigned char* Table(unsigned index){
    static const unsigned char tables[1536]={
#include "SwvenTables.inc"
    };
    return tables+256*(index<6?index:5);
}
inline void Decode(unsigned char* data,int length,unsigned index){
    const unsigned char* map=Table(index);
    for(int i=0;i<length;i++)data[i]=map[data[i]];
}
inline void Encode(unsigned char* data,int length,unsigned index){
    const unsigned char* map=Table(index);
    unsigned char inverse[256];
    for(unsigned i=0;i<256;i++)inverse[map[i]]=(unsigned char)i;
    for(int i=0;i<length;i++)data[i]=inverse[data[i]];
}
}
