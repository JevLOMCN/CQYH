#pragma once
namespace cqyh { namespace bicheng {
enum MainAttribute { Physical, Magic, Tao, Stab, Archery };
// Native class order: Warrior, Mage, Rogue, Archer, Taoist, Spear, Sorcerer.
constexpr int Weapon(int cls) {
    constexpr int ids[]={99900030,99900046,99900061,99900074,99900047,99900104,99900204};
    return cls>=0&&cls<7?ids[cls]:0;
}
constexpr int WeaponClass(int id) {
    for(int i=0;i<7;++i)if(Weapon(i)==id)return i;
    return -1;
}
constexpr MainAttribute Attribute(int cls) {
    return cls==1||cls==6?Magic:cls==4?Tao:cls==2?Stab:cls==3?Archery:Physical;
}
// The two exclusive destiny weapons reuse the native physical-upgrade byte.
// Conversion and equip rollback both interpret it as their dedicated attribute;
// ItemInfo v3 and persisted role blocks remain unchanged.
constexpr MainAttribute PhysicalByteAttribute(int id) {
    return id==99900061?Stab:id==99900074?Archery:Physical;
}
template<class Info> bool Initialize(Info& v,int id,int level) {
    const int cls=WeaponClass(id);
    if(cls<0||level<1||level>7)return false;
    v.m_byLevelupTimes=level;
    v.m_byLevelupPhyPoint=0;v.m_byLevelupMagPoint=0;v.m_byLevelupTaoPoint=0;
    if(Attribute(cls)==Magic)v.m_byLevelupMagPoint=level;
    else if(Attribute(cls)==Tao)v.m_byLevelupTaoPoint=level;
    else v.m_byLevelupPhyPoint=level;
    v.m_byLevelupTypeHidden=0;v.m_byLevelupPointHidden=0;
    return true;
}
struct Recipe { int material; int reward; };
constexpr Recipe Exchange(int option) {
    if(option==51)return {91185,1500069};
    constexpr int shoulders[]={99990512,99990522,99990532,99990542,99990552,99990562,99990572};
    constexpr int wrists[]={99990516,99990526,99990536,99990546,99990556,99990566,99990576};
    constexpr int cloaks[]={99950013,99950023,99950033,99950073,99950083,99950093,99950103};
    if(option>=61&&option<=67)return {111005,shoulders[option-61]};
    if(option>=71&&option<=77)return {111005,wrists[option-71]};
    if(option>=81&&option<=87)return {111005,cloaks[option-81]};
    return {0,0};
}
}}
