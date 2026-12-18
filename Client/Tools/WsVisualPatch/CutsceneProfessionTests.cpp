#include "CutsceneProfessionPolicy.h"
#include <cassert>
#include <cstdint>
using ws::visual::CutsceneProfessionOverride;

// Exact originalShipping six-entry jump table atRVA12531B8, disassembled with
// its gender comparison(dl==1 is male, all other values follow legacy female).
constexpr int Original(std::uint8_t profession,std::uint8_t gender)
{
    constexpr int male[]={0,2,4,6,9,11};
    return profession<6 ? male[profession]+(gender!=1) : 8;
}
constexpr int Patched(std::uint8_t profession,std::uint8_t gender)
{
    const int override=CutsceneProfessionOverride(profession,gender);
    return override<0 ? Original(profession,gender) : override;
}
int main()
{
    for(int profession=0;profession<6;++profession)
        for(int gender=0;gender<256;++gender)
            assert(Patched(static_cast<std::uint8_t>(profession),static_cast<std::uint8_t>(gender))
                ==Original(static_cast<std::uint8_t>(profession),static_cast<std::uint8_t>(gender)));
    assert(Original(6,1)==8 && Original(6,2)==8);
    assert(Patched(6,1)==13 && Patched(6,2)==14);
    assert(Patched(6,0)==8 && Patched(6,3)==8);
    assert(CutsceneProfessionOverride(6,1,13)==-1);
    assert(CutsceneProfessionOverride(6,2,14)==-1);
    assert(CutsceneProfessionOverride(6,1,0)==-1);
    assert(CutsceneProfessionOverride(6,2,33)==-1);
    assert(CutsceneProfessionOverride(6,1,15)==13);
    assert(CutsceneProfessionOverride(6,2,15)==14);
    for(int profession=7;profession<256;++profession)
        for(int gender=0;gender<256;++gender)
            assert(Patched(static_cast<std::uint8_t>(profession),static_cast<std::uint8_t>(gender))
                ==Original(static_cast<std::uint8_t>(profession),static_cast<std::uint8_t>(gender)));
}
