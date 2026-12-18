namespace domain_policy {
inline bool Primary(int id)
{
    switch(id){case 6045:case 6048:case 6049:case 6050:case 6053:case 6055:case 6056:case 6058:return true;default:return false;}
}
inline int StrengthenFlat(bool learnedParent,bool learnedStrength,int family,int id,int configured)
{
    if(!learnedParent || !learnedStrength || family!=2 || (id!=6048 && id!=6049 && id!=6055 && id!=6056))return 0;
    return configured<0?0:configured>4?4:configured;
}
inline bool Tongtian(int rune,int id,bool bothFamilies)
{
    return rune==2 && (id==30052 || id==3010) && bothFamilies;
}
inline int AreaChance(int perLevel,int level)
{
    if(perLevel<=0 || level<=0)return 0;
    if(perLevel>10000)perLevel=10000;if(level>7)level=7;
    const int chance=perLevel*level;return chance>10000?10000:chance;
}
}
