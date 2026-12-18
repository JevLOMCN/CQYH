#pragma once
#include <array>
#include <cstdint>

namespace cqyh::strengthen {
struct Skill { int job,slot,spell,book; };
constexpr Skill skills[] = {
    {0,1,1132,38001}, // 强化攻杀剑术
    {0,2,1135,38002}, // 强化野蛮冲撞
    {1,1,2738,38004}, // 强化瞬息移动
    {1,2,2741,38003}, // 强化诱惑之光
    {2,1,1732,38007}, // 强化潜行术
    {2,2,1733,38008}, // 强化致残毒药
    {3,1,2143,38009}, // 强化二连射
    {3,2,2144,38010}, // 强化战术标记
    {4,1,3101,38005}, // 强化精神力战法
    {4,2,3104,38006}, // 强化施毒术
    {5,1,1304,38011}, // 强化狂飙突刺
    {5,2,1305,38012}, // 强化钩镰枪法
    {6,1,3303,38013}, // 强化驭魂咒
    {6,2,3304,38014}, // 强化妖能化晶
};
constexpr const Skill* ByBook(int id) {
    for(const auto& skill:skills) if(skill.book==id)return &skill;
    return nullptr;
}
constexpr const Skill* BySpell(int id) {
    for(const auto& skill:skills) if(skill.spell==id)return &skill;
    return nullptr;
}
struct Slot { int level=0; bool active=false; };
enum class Result { Ok, WrongClass, TooLow, Invalid, AlreadyKnown, Unknown, Maximum, Limit };
enum class Action { Learn, Activate, Disable, Upgrade };
struct Change {
    Result result;
    Slot next{};
    int book=0, quantity=0, stone=0, stones=0;
};
// Only the game world commits state, after the inventory transaction succeeds.
constexpr Change Plan(const Skill* row,int job,int level,Slot old,Action op,int otherActive,int limit) {
    if(!row || old.level<0 || old.level>3 || (old.active && !old.level))
        return {Result::Invalid};
    if(row->job!=job)return {Result::WrongClass};
    if(level<40)return {Result::TooLow};
    if(op==Action::Learn) {
        if(old.level)return {Result::AlreadyKnown};
        return {Result::Ok,{1,false},row->book,1};
    }
    if(!old.level)return {Result::Unknown};
    if(op==Action::Upgrade) {
        if(old.level==3)return {Result::Maximum};
        return {Result::Ok,{old.level+1,old.active},row->book,1,38902,old.level*500};
    }
    if(op!=Action::Activate && op!=Action::Disable)return {Result::Invalid};
    if(op==Action::Activate && !old.active && otherActive>=limit)return {Result::Limit};
    return {Result::Ok,{old.level,op==Action::Activate}};
}
}
