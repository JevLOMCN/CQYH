#include "ws_cinematic_protocol.h"
#include <cassert>
#include <iostream>
using namespace cqyh::ws;
int main() {
    assert(DecodeCinematicInbound(std::vector<std::uint8_t>{25,0}).status==Status::Ok);
    assert(DecodeCinematicInbound(std::vector<std::uint8_t>{25,0,1}).status==Status::Malformed);
    assert(DecodeCinematicInbound(std::vector<std::uint8_t>{24,0}).status==Status::Unsupported);
    assert(DecodeCinematicInbound(std::vector<std::uint8_t>{25}).status==Status::Malformed);
    std::vector<std::uint8_t> event{183,0,1,133,0,0x34,0x12,0,0,1,0,0,0};
    auto converted=EncodeCinematicOutbound(event);
    assert(converted.status==Status::Ok&&converted.bytes[0]==187);
    for(unsigned i=2;i<event.size();++i)assert(converted.bytes[i]==event[i]);
    // The same path carries native stop/reset values, without forging success.
    event[9]=0;converted=EncodeCinematicOutbound(event);
    assert(converted.status==Status::Ok&&converted.bytes[9]==0);
    for(auto index:{122,123,124,125,126,127,128,132,133,134,135,140,161,162,163,164,165,166,169,170,173,174,175,176}) {
        event[3]=static_cast<std::uint8_t>(index);
        assert(EncodeCinematicOutbound(event).status==Status::Ok);
    }
    for(auto index:{0,1,121,129,130,131,136,160,167,168,177,194}) {
        event[3]=static_cast<std::uint8_t>(index);
        assert(EncodeCinematicOutbound(event).status==Status::Unsupported);
    }
    event[3]=133;event[2]=2;
    assert(EncodeCinematicOutbound(event).status==Status::Unsupported);
    event[3]=15;
    converted=EncodeCinematicOutbound(event);
    assert(converted.status==Status::Ok&&converted.bytes[2]==2&&converted.bytes[3]==15);
    event[3]=32;assert(EncodeCinematicOutbound(event).status==Status::Unsupported);
    event[3]=133;
    event[2]=1;
    for(unsigned n=2;n<event.size();++n)
        assert(EncodeCinematicOutbound(std::span(event).first(n)).status==Status::Malformed);
    event.push_back(0);assert(EncodeCinematicOutbound(event).status==Status::Malformed);
    assert(EncodeCinematicOutbound(std::vector<std::uint8_t>{181,0}).status==Status::Unsupported);
    std::vector<std::uint8_t> scene{180,0,16,0,1,0,2,0,0,0,15,0,3,0,0,0};
    converted=EncodeCinematicOutbound(scene);
    assert(converted.status==Status::Ok&&converted.bytes[0]==184);
    for(unsigned i=2;i<scene.size();++i)assert(converted.bytes[i]==scene[i]);
    scene[10]=1;assert(EncodeCinematicOutbound(scene).status==Status::Malformed);
    scene[10]=32;assert(EncodeCinematicOutbound(scene).status==Status::Malformed);
    scene[10]=15;scene[2]=10;assert(EncodeCinematicOutbound(scene).status==Status::Malformed);
    std::cout<<"Cinematic start/reset preservation, native cancel, namespace and index isolation passed\n";
}
