#pragma once
#include <cstdint>

namespace ws::visual {
// ActualWS map output order, after the six original professions and Error8:
// Sorcerer_M13 / Sorcerer_F14. Original byte gender encoding is1=male,2=female.
// -1 means delegate unchanged to the actual shipped function, including all
// six old professions and malformed/unknown values.
constexpr int CutsceneProfessionOverride(std::uint8_t profession,std::uint8_t gender,int outputs=15)
{
    return outputs>=15 && outputs<=32 && profession==6 && gender==1 ? 13
        : outputs>=15 && outputs<=32 && profession==6 && gender==2 ? 14 : -1;
}
}
