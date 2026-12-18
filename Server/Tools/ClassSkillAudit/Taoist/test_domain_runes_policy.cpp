#include <cassert>
#include <initializer_list>
#include "domain_runes_policy.inc"
int main()
{
    for(int rank=0;rank<4;++rank)
    {
        for(int id:{6048,6049,6055,6056})assert(domain_policy::StrengthenFlat(true,true,2,id,rank+1)==rank+1);
        for(int id:{6045,6050,6053,6058,60550,6051,6068,30052})assert(domain_policy::StrengthenFlat(true,true,2,id,rank+1)==0);
        assert(domain_policy::StrengthenFlat(false,true,2,6048,rank+1)==0);
        assert(domain_policy::StrengthenFlat(true,false,2,6048,rank+1)==0);
        assert(domain_policy::StrengthenFlat(true,true,1,6045,rank+1)==0);
        assert(domain_policy::StrengthenFlat(true,true,0,6068,rank+1)==0);
    }
    assert(domain_policy::StrengthenFlat(true,true,2,6048,99)==4);
    assert(domain_policy::StrengthenFlat(true,true,2,6048,-1)==0);
    for(int rune=0;rune<4;++rune)for(int families=0;families<4;++families)
        for(int id:{30052,3010,30280,6048,30101,3005})
            assert(domain_policy::Tongtian(rune,id,families==3)==(rune==2 && families==3 && (id==30052 || id==3010)));
    assert(domain_policy::AreaChance(300,0)==0);assert(domain_policy::AreaChance(300,-1)==0);
    assert(domain_policy::AreaChance(300,1)==300);assert(domain_policy::AreaChance(300,7)==2100);
    assert(domain_policy::AreaChance(300,99)==2100);assert(domain_policy::AreaChance(10000,7)==10000);
    assert(domain_policy::AreaChance(-1,7)==0);
}
