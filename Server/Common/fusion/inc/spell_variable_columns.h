#pragma once
#include <string_view>
namespace cqyh { namespace spell_variables {
constexpr int ColumnCount=12;
constexpr int XSlot(std::string_view name) {
    return name=="X1"?0:name=="X2"?1:name=="X3"?2:name=="X4"?3:-1;
}
constexpr bool ExtendedX(std::string_view name) {
    return (name.size()==2&&name[0]=='X'&&name[1]>='5'&&name[1]<='9')
        ||name=="X10"||name=="X11"||name=="X12";
}
}}
