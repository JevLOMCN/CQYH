#pragma once
#include <array>
#include <charconv>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
namespace cqyh::ws::mall {
inline unsigned ClassMask(std::string_view value){
    while(!value.empty()&&(value.back()=='\r'||value.back()==' '))value.remove_suffix(1);
    if(value.empty()||value=="clsAll")return 127;
    constexpr std::array<std::string_view,7> names={"clsWarrior","clsMage","clsRogue","clsArcher","clsTaoist","clsSpear","clsSorcerer"};
    unsigned mask=0;
    while(!value.empty()){
        auto end=value.find(',');auto word=value.substr(0,end);
        while(!word.empty()&&(word.front()==' '||word.front()=='\"'))word.remove_prefix(1);
        while(!word.empty()&&(word.back()==' '||word.back()=='\"'||word.back()=='\r'))word.remove_suffix(1);
        bool found=false;for(unsigned i=0;i<names.size();++i)if(word==names[i]){mask|=1u<<i;found=true;break;}
        if(!found)return 0;
        if(end==value.npos)break;value.remove_prefix(end+1);
    }
    return mask;
}
inline std::vector<std::string_view> Columns(std::string_view row){
    std::vector<std::string_view> result;
    for(;;){auto end=row.find('\t');result.push_back(row.substr(0,end));if(end==row.npos)break;row.remove_prefix(end+1);}return result;
}
inline void Load(std::istream& input,std::unordered_map<unsigned,unsigned>& result){
    std::string line;if(!std::getline(input,line))return;
    if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);
    if(!line.empty()&&line.back()=='\r')line.pop_back();
    auto header=Columns(line);std::size_t id=header.size(),cls=header.size();
    for(std::size_t i=0;i<header.size();++i){if(header[i]=="ID")id=i;if(header[i]=="RequireClass")cls=i;}
    if(id==header.size()||cls==header.size())return;
    while(std::getline(input,line)){
        auto cells=Columns(line);if(id>=cells.size()||cls>=cells.size())continue;
        unsigned key=0;auto parsed=std::from_chars(cells[id].data(),cells[id].data()+cells[id].size(),key);
        if(parsed.ec!=std::errc()||parsed.ptr!=cells[id].data()+cells[id].size()||key==0)continue;
        result.emplace(key,ClassMask(cells[cls]));
    }
}
inline unsigned ItemClassMask(unsigned id){
    // Inscription stones have an extra job restriction in RuneItem even though
    // their generic item RequireClass allows all jobs to carry the material.
    if(id>=21001&&id<=21007){constexpr unsigned masks[]={1,2,16,4,8,32,64};return masks[id-21001];}
    if(id>=21011&&id<=21017){constexpr unsigned masks[]={1,2,16,4,8,32,64};return masks[id-21011];}
    // control.py starts in bin. Standalone gates start in bin/gateserver.
    // Resolve both tables from the same configuration root once per process.
    static const auto classes=[]{
        std::unordered_map<unsigned,unsigned> data;
        for(const std::string root:{"commonconfig/setting/","../commonconfig/setting/"}){
            std::ifstream items(root+"item.txt",std::ios::binary);
            if(!items)continue;
            Load(items,data);
            std::ifstream armor(root+"item_armor.txt",std::ios::binary);
            Load(armor,data);
            break;
        }
        return data;
    }();
    auto found=classes.find(id);return found==classes.end()?0:found->second;
}
}
