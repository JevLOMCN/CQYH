#include "ws_mount_protocol.h"
#include "ws_player_context.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
using namespace cqyh::ws;
int main(){
 MountState a,b;a.role=42;
 auto r=EncodeMountOutbound(std::vector<std::uint8_t>{28,0,6,0,2,3},a);
 assert(r.status==Status::Ok&&r.bytes.size()==18&&r.bytes[14]==2&&r.bytes[16]==3);
 r=EncodeMountOutbound(std::vector<std::uint8_t>{141,0,2,0,0,0},a);
 assert(r.status==Status::Ok&&r.bytes==std::vector<std::uint8_t>({144,0,42,0,0,0,2}));
 r=EncodeMountOutbound(std::vector<std::uint8_t>{38,1,2,3,0,0,0,1,2,3},a);
 assert(r.status==Status::Ok&&r.bytes[4]==2&&r.bytes[6]==3&&r.bytes[14]==2);
 assert(b.owned.empty()&&b.souls[0]==0);
 for(unsigned id:{4u,5u,6u,43u,56u,100u,101u,102u}) {
  auto packet=EncodeMountOutbound(std::vector<std::uint8_t>{141,0,static_cast<std::uint8_t>(id),0,0,0},a);
  assert(packet.status==Status::Ok&&packet.bytes[2]==42&&packet.bytes[6]==id);
 }
 MountState missingOwner;assert(EncodeMountOutbound(std::vector<std::uint8_t>{141,0,4,0,0,0},missingOwner).status==Status::Malformed&&missingOwner.owned.empty());
 auto old=a.owned;
 assert(EncodeMountOutbound(std::vector<std::uint8_t>{28,0,5,0},a).status==Status::Malformed&&a.owned==old);
 assert(EncodeMountOutbound(std::vector<std::uint8_t>{141,0,0,0,0,0},a).status==Status::Malformed);
 assert(EncodeMountOutbound(std::vector<std::uint8_t>{142,0,1,0,0,0,2},a).bytes[0]==145);
 assert(EncodeMountOutbound(std::vector<std::uint8_t>{143,0,1,0,0,0},a).bytes[0]==146);
 r=DecodeMountInbound(std::vector<std::uint8_t>{219,0,4,2,0});assert(r.status==Status::Ok&&r.bytes.size()==14&&r.bytes[2]==1&&r.bytes[6]==4&&r.bytes[10]==2);
 r=DecodeMountInbound(std::vector<std::uint8_t>{219,0,4,0,0});assert(r.bytes[2]==2);
 assert(DecodeMountInbound(std::vector<std::uint8_t>{219,0,5,2,0}).status==Status::Malformed);
 assert(DecodeMountInbound(std::vector<std::uint8_t>{219,0,1,2,1}).status==Status::Malformed);
 r=DecodeMountInbound(std::vector<std::uint8_t>{218,0,2});assert(r.bytes[2]==3&&r.bytes[6]==2);
 a.role=10;
 r=EncodeMountOutbound(std::vector<std::uint8_t>{183,0,1,251,7,10,0,0,0,2,0,0,0},a);assert(r.status==Status::Ok&&r.bytes==std::vector<std::uint8_t>({61,1,2}));
 assert(EncodeMountOutbound(std::vector<std::uint8_t>{183,0,1,251,7,11,0,0,0,2,0,0,0},a).status==Status::Malformed);
 assert(EncodeMountOutbound(std::vector<std::uint8_t>{183,0,1,250,7,10,0,0,0,2,0,0,0},a).status==Status::Unsupported);
 PlayerContext p;p.Observe(1,10,30);p.Mounts(1)->owned={2};p.Observe(1,11,30);assert(p.Mounts(1)->owned.empty());
 p.Observe(2,11,30);assert(!p.Mounts(1)&&p.Mounts(2));p.Forget(2);assert(!p.Mounts(2));
}
