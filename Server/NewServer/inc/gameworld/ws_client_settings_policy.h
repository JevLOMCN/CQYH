#pragma once
#include <cstddef>
#include <cstdint>
namespace cqyh { namespace client_settings {
constexpr unsigned Count=256, LegacyCount=128;
// rbtVariable retains the historical count/6-byte rows, followed by either
// the original 512-byte settings or the new 1024-byte settings. No role fields
// or role variables are renumbered. Validate before any pointer walk/mutation.
inline bool Layout(std::uint32_t size,std::int32_t rows,std::uint32_t& tail) {
 if(size<4||rows<0||rows>2048)return false;
 const auto prefix=4u+std::uint32_t(rows)*6u;
 if(size<prefix)return false;tail=size-prefix;
 if(tail==Count*4u+32u||tail==Count*4u+96u){tail=Count*4u;return true;}
 return tail==LegacyCount*4u||tail==Count*4u;
}
}}
