#pragma once
#include <cstdint>
namespace owned_lifecycle_dispatch {
inline bool MayRearmCleared(bool wasOwned,bool realSavedReturn,unsigned state,std::uint64_t now,std::uint64_t deadline){
 return wasOwned&&realSavedReturn&&(state==2||state==3)&&deadline&&now<=deadline;
}
}
