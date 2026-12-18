#pragma once
namespace ws::visual {
inline constexpr const wchar_t* AppearanceEvent(int profession,int gender) {
 return profession==6 ? (gender==1?L"SO-M-END":gender==2?L"SO-F-END":nullptr) : nullptr;
}
}