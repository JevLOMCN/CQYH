#pragma once
#include "ws_story_route.h"
namespace cqyh::story {
constexpr int Count=sizeof(route)/sizeof(route[0]);
constexpr bool Contains(int quest){
 for(int id:route)if(id==quest)return true;
 return false;
}
template<class Done,class Active>
int Next(Done done,Active active){
 // Resolve from the furthest actual completion. Older saves may have gaps.
 for(int i=Count-1;i>=0;--i){
  if(active(route[i]))return 0;
  if(done(route[i]))return i+1<Count?route[i+1]:0;
 }
 return 0;
}
}
