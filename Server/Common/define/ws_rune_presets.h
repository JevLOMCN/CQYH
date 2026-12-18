#pragma once
// Tagged use of the two previously unused trailing rune words. Old untagged
// six-rune items remain unchanged; ItemInfo version/size and wire ABI stay fixed.
namespace cqyh::rune_presets {
inline bool Tagged(unsigned marker){return marker==65534u||marker==65535u;}
inline unsigned Active(unsigned marker){return marker==65535u?1u:0u;}
inline unsigned Marker(unsigned active){return active?65535u:65534u;}
inline unsigned InactiveProgress(unsigned words){return words*10000u;}
inline unsigned PackProgress(unsigned progress){return progress/10000u>65535u?65535u:progress/10000u;}
}
