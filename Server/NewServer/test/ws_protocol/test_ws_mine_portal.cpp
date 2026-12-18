#include "ws_mine_portal.h"
#include <cassert>
#include <cstdio>
int main(){
 using namespace cqyh::mine;
 for(auto r:routes){
  assert(Find(r.from,r.link,r.to));
  assert(!Find(r.from,r.link,r.from));
  assert(Find(r.to,r.reverse,r.from));
  Arrival a{r.to,r.reverse,r.x*1024,r.y*1024};
  assert(a.Blocks(r.to,r.reverse)&&!a.Blocks(r.to,r.reverse+1));
  assert(!a.Blocks(r.from,r.reverse));
  for(int i=0;i<60;++i)assert(a.Keep(r.to,a.x,a.y,20));
  assert(!a.Keep(r.to,a.x,a.y,20));
  a.frames=0;assert(!a.Keep(r.to,a.x+500*1024,a.y,20));
 }
 puts("4 routes, reverse-only, movement, expiry OK");
}
