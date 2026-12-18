#pragma once
#include <array>
#include <bitset>
#include <charconv>
#include <optional>
#include <string_view>
#include <string>
#include <unordered_set>
#include <cstdint>
namespace cqyh::ws {
inline constexpr std::size_t QuestRoleLimit=2048;
using QuestRoleIndices=std::bitset<QuestRoleLimit>;

// Uses the same actual native table as the inbound quest ID guard.
inline std::optional<std::unordered_set<std::uint32_t>> ParseNativeQuestIds(
    std::string_view text, QuestRoleIndices* progress=nullptr) {
    if(text.size()>32u*1024u*1024u)return std::nullopt;
    // Native CTabFile tables may be UTF16, and QuestTempID is not column0.
    // Only ASCII header/numeric cells are consumed; other text is never used.
    std::string ascii;
    if(text.starts_with("\xFF\xFE")||text.starts_with("\xFE\xFF")) {
        if(text.size()%2)return std::nullopt;
        bool little=static_cast<unsigned char>(text[0])==0xff;
        ascii.reserve(text.size()/2);
        for(std::size_t i=2;i<text.size();i+=2) {
            unsigned a=static_cast<unsigned char>(text[i]),b=static_cast<unsigned char>(text[i+1]);
            unsigned ch=little?a+(b<<8):b+(a<<8);
            ascii.push_back(ch<128?static_cast<char>(ch):'?');
        }
        text=ascii;
    }
    if(text.starts_with("\xEF\xBB\xBF"))text.remove_prefix(3);
    auto end=text.find('\n');if(end==text.npos)return std::nullopt;
    auto header=text.substr(0,end);if(!header.empty()&&header.back()=='\r')header.remove_suffix(1);
    std::size_t column=0,found=0,questColumn=0;
    constexpr std::size_t absent=static_cast<std::size_t>(-1);
    const std::array pairs{
        std::pair{"VarLimit.CheckVarType1","VarLimit.CheckVarID1"},
        std::pair{"VarLimit.CheckVarType2","VarLimit.CheckVarID2"},
        std::pair{"CheckVar.CheckVarType1","CheckVar.CheckVarID1"},
        std::pair{"CheckVar.CheckVarType2","CheckVar.CheckVarID2"},
        std::pair{"CheckVar.CheckVarType3","CheckVar.CheckVarID3"},
        std::pair{"CheckVar.CheckVarType4","CheckVar.CheckVarID4"},
    };
    std::array<std::size_t,pairs.size()> types{}, indices{};
    types.fill(absent);
    indices.fill(absent);
    QuestRoleIndices roleIndices;
    while(true) {
        auto tab=header.find('\t');auto cell=header.substr(0,tab);
        if(cell=="QuestTempID"){questColumn=column;++found;}
        if(progress) for(std::size_t i=0;i<pairs.size();++i) {
            if(cell==pairs[i].first) types[i]=column;
            if(cell==pairs[i].second) indices[i]=column;
        }
        if(tab==header.npos)break;header.remove_prefix(tab+1);++column;
    }
    if(found!=1)return std::nullopt;
    text.remove_prefix(end+1);std::unordered_set<std::uint32_t> ids;
    while(!text.empty()) {
        end=text.find('\n');auto row=text.substr(0,end);
        if(end==text.npos)text={};else text.remove_prefix(end+1);
        if(!row.empty()&&row.back()=='\r')row.remove_suffix(1);
        if(row.empty())continue;
        std::string_view cell;
        std::array<std::string_view,pairs.size()> typeCells{}, indexCells{};
        for(std::size_t i=0;;++i) {
            const auto tab=row.find('\t');
            const auto value=row.substr(0,tab);
            if(i==questColumn) cell=value;
            if(progress) for(std::size_t entry=0;entry<pairs.size();++entry) {
                if(i==types[entry]) typeCells[entry]=value;
                if(i==indices[entry]) indexCells[entry]=value;
            }
            if(tab==row.npos) {
                if(i<questColumn)return std::nullopt;
                break;
            }
            row.remove_prefix(tab+1);
        }
        if(cell.empty()||cell=="Server"||cell=="Client"||cell=="N/A"||cell=="Both")continue;
        std::uint32_t id=0;auto parsed=std::from_chars(cell.data(),cell.data()+cell.size(),id);
        if(parsed.ec!=std::errc{}||parsed.ptr!=cell.data()+cell.size())return std::nullopt;
        if(id==0)continue;
        if(id>0x7fffffffu||!ids.insert(id).second||ids.size()>100000)return std::nullopt;
        if(progress) for(std::size_t i=0;i<pairs.size();++i) {
            if(typeCells[i]!="vtRole") continue;
            const auto value=indexCells[i];
            if(value.empty()) return std::nullopt;
            std::uint32_t index=0;
            const auto number=std::from_chars(value.data(),value.data()+value.size(),index);
            if(number.ec!=std::errc{} || number.ptr!=value.data()+value.size() || index>=QuestRoleLimit)
                return std::nullopt;
            roleIndices.set(index);
        }
    }
    if(ids.empty())return std::nullopt;
    if(progress)*progress=roleIndices;
    return ids;
}
}

