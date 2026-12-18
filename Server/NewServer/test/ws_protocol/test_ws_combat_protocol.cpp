#include "ws_combat_protocol.h"
#include <cassert>
#include <iostream>
using namespace cqyh::ws;
using Bytes=std::vector<std::uint8_t>;
static Bytes Packet(unsigned id,unsigned size){Bytes p(size);p[0]=static_cast<std::uint8_t>(id);p[1]=static_cast<std::uint8_t>(id>>8);return p;}
int main() {
    for(unsigned state:{0u,1u}) {
        auto freeze=Packet(52,13);freeze[2]=0x51;freeze[5]=0x10;freeze[6]=state;
        freeze[7]=0xfe;freeze[9]=0x32;freeze[11]=0x74;
        auto r=EncodeCombatOutbound(freeze);assert(r.status==Status::Ok&&r.bytes==freeze);
        freeze[6]=2;assert(EncodeCombatOutbound(freeze).status==Status::Malformed);freeze[6]=state;
        freeze.pop_back();assert(EncodeCombatOutbound(freeze).status==Status::Malformed);
        freeze.push_back(0);freeze.push_back(0);assert(EncodeCombatOutbound(freeze).status==Status::Malformed);
    }
    assert(EncodeCombatOutbound(Packet(52,13)).status==Status::Malformed);
    for(auto spec:{std::pair{107u,10u},std::pair{121u,30u},std::pair{122u,18u},std::pair{123u,5u},std::pair{124u,6u}}){
        auto p=Packet(spec.first,spec.second);
        for(unsigned i=2;i<p.size();++i)p[i]=static_cast<std::uint8_t>(i*19);
        auto expected=p;expected[0]=static_cast<std::uint8_t>(spec.first+2);
        if(spec.first==121)expected[2]=expected[3]=0;
        auto result=EncodeCombatOutbound(p);assert(result.status==Status::Ok&&result.bytes==expected);
        p.pop_back();assert(EncodeCombatOutbound(p).status==Status::Malformed);
        p.push_back(0);p.push_back(0);assert(EncodeCombatOutbound(p).status==Status::Malformed);
    }
    for(unsigned count:{0u,1u,3u}){
        auto p=Packet(106,4+28*count);p[2]=static_cast<std::uint8_t>(p.size());
        for(unsigned i=4;i<p.size();++i)p[i]=static_cast<std::uint8_t>(i*31);
        auto expected=p;expected[0]=108;
        for(unsigned offset=4;offset<p.size();offset+=28)expected[offset]=expected[offset+1]=0;
        auto result=EncodeCombatOutbound(p);assert(result.status==Status::Ok&&result.bytes==expected);
        p[2]^=1;assert(EncodeCombatOutbound(p).status==Status::Malformed);p[2]^=1;
        p.push_back(0);p[2]=static_cast<std::uint8_t>(p.size());
        assert(EncodeCombatOutbound(p).status==Status::Malformed);
    }
    for(auto spec:{std::pair{88u,9u},std::pair{89u,4u}}){
        auto p=Packet(spec.first,spec.second);for(unsigned i=2;i<p.size();++i)p[i]=static_cast<std::uint8_t>(i*29);
        auto expected=p;expected[0]=static_cast<std::uint8_t>(spec.first+1);
        auto r=EncodeCombatOutbound(p);assert(r.status==Status::Ok&&r.bytes==expected);
        p.pop_back();assert(EncodeCombatOutbound(p).status==Status::Malformed);
    }
    for(auto spec:{std::pair{71u,36u},std::pair{114u,21u},std::pair{115u,10u},std::pair{116u,21u}}){
        auto p=Packet(spec.first,spec.second);for(unsigned i=2;i<p.size();++i)p[i]=static_cast<std::uint8_t>(i*17);
        auto expected=p;expected[0]=static_cast<std::uint8_t>(spec.first==71?71:spec.first+2);
        auto r=EncodeCombatOutbound(p);assert(r.status==Status::Ok&&r.bytes==expected);
        p.pop_back();assert(EncodeCombatOutbound(p).status==Status::Malformed);
        p.push_back(0);p.push_back(0);assert(EncodeCombatOutbound(p).status==Status::Malformed);
    }
    for(unsigned delta:{0u,27u,0xfffffff1u,0x80000000u}){
        auto p=Packet(117,20);for(unsigned i=0;i<4;++i)p[16+i]=static_cast<std::uint8_t>(delta>>(8*i));
        p[2]=0x51;p[6]=0x5a;p[8]=31;p[12]=0x2a;
        auto expected=p;expected[0]=119;expected.resize(22,0);
        auto r=EncodeCombatOutbound(p);assert(r.status==Status::Ok&&r.bytes==expected);
        p.push_back(0);assert(EncodeCombatOutbound(p).status==Status::Malformed);
    }
    for(unsigned count:{0u,1u,100u,4368u}){
        auto p=Packet(118,4+count*15);p[2]=static_cast<std::uint8_t>(p.size());p[3]=static_cast<std::uint8_t>(p.size()>>8);
        for(unsigned i=4;i<p.size();++i)p[i]=static_cast<std::uint8_t>(i*13);
        auto expected=p;expected[0]=120;
        auto r=EncodeCombatOutbound(p);assert(r.status==Status::Ok&&r.bytes==expected);
        p[2]^=1;assert(EncodeCombatOutbound(p).status==Status::Malformed);p[2]^=1;
        p.push_back(0);p[2]=static_cast<std::uint8_t>(p.size());p[3]=static_cast<std::uint8_t>(p.size()>>8);
        assert(EncodeCombatOutbound(p).status==Status::Malformed);
    }
    for(auto delta:{0u,17u,0xffffffffu,0x80000000u}){
        auto p=Packet(103,10);p[2]=31;for(unsigned i=0;i<4;++i)p[6+i]=static_cast<std::uint8_t>(delta>>(8*i));
        auto r=EncodeCombatOutbound(p);p[0]=104;assert(r.status==Status::Ok&&r.bytes==p);
        p[0]=103;p.pop_back();assert(EncodeCombatOutbound(p).status==Status::Malformed);
    }
    for(unsigned id:{55u,56u})for(unsigned type:{0u,1u,255u}){
        auto p=Packet(id,7);p[2]=0x23;p[5]=0x10;p[6]=static_cast<std::uint8_t>(type);
        auto r=EncodeCombatOutbound(p);assert(r.status==Status::Ok&&r.bytes==p);
        p.pop_back();assert(EncodeCombatOutbound(p).status==Status::Malformed);
        p.push_back(0);p.push_back(0);assert(EncodeCombatOutbound(p).status==Status::Malformed);
    }
    assert(EncodeCombatOutbound(Packet(55,7)).status==Status::Malformed);
    {
        auto native=Packet(57,46);
        for(unsigned i=2;i<46;++i)native[i]=static_cast<std::uint8_t>(i);
        auto converted=EncodeCombatOutbound(native);
        assert(converted.status==Status::Ok && converted.bytes.size()==55);
        for(unsigned i=0;i<8;++i)assert(converted.bytes[2+i]==native[38+i]);
        for(unsigned i=0;i<36;++i)assert(converted.bytes[10+i]==native[2+i]);
        assert(converted.bytes[46]==4);
        for(unsigned i=1;i<9;++i)assert(converted.bytes[46+i]==native[11+i]);
        native.pop_back();assert(EncodeCombatOutbound(native).status==Status::Malformed);
    }
    assert(CombatFlagsToWs(0)==0&&CombatFlagsToWs(0x20)==0x20);
    assert(CombatFlagsToWs(1)==0x400&&CombatFlagsToWs(2)==2);
    assert(CombatFlagsToWs(4)==4&&CombatFlagsToWs(8)==8&&CombatFlagsToWs(16)==16);
    assert(CombatFlagsToWs(0x40)==0x40&&CombatFlagsToWs(0x80)==0x80&&CombatFlagsToWs(0x100)==0x100);
    assert(CombatFlagsToWs(0x1ff)==0x5fe&&!CombatFlagsToWs(0x200));
    for(auto spec:{std::pair{92u,10u},{93u,25u},{97u,13u},{98u,5u}}) {
        auto p=Packet(spec.first,spec.second);p.back()=0xa5;
        auto r=EncodeCombatOutbound(p);assert(r.status==Status::Ok&&r.bytes[0]==spec.first+1&&r.bytes.back()==0xa5);
        p.pop_back();assert(EncodeCombatOutbound(p).status==Status::Malformed);
        p.push_back(0);p.push_back(0);assert(EncodeCombatOutbound(p).status==Status::Malformed);
    }
    for(unsigned native:{94u,95u})for(unsigned count:{0u,1u,255u}) {
        unsigned prefix=native==94?16:15;auto p=Packet(native,prefix+count*8);
        p[2]=static_cast<std::uint8_t>(p.size());p[3]=static_cast<std::uint8_t>(p.size()>>8);p[prefix-1]=static_cast<std::uint8_t>(count);
        for(unsigned i=0;i<count;++i){auto at=prefix+i*8;p[at]=0x23;p[at+4]=1;p[at+6]=0xf4;p[at+7]=1;}
        auto r=EncodeCombatOutbound(p);assert(r.status==Status::Ok&&r.bytes[0]==native+1&&r.bytes.size()==p.size());
        for(unsigned i=0;i<count;++i){auto at=prefix+i*8;assert(r.bytes[at]==0x23&&r.bytes[at+4]==0&&r.bytes[at+5]==4&&r.bytes[at+6]==0xf4&&r.bytes[at+7]==1);}
        p[2]^=1;assert(EncodeCombatOutbound(p).status==Status::Malformed);p[2]^=1;
        p.push_back(0);assert(EncodeCombatOutbound(p).status==Status::Malformed);
    }
    auto hit=Packet(96,28);hit[17]=0xff;hit[18]=0xff;hit[19]=0xff;hit[20]=0xff;hit[23]=0x7d;hit[25]=0x21;hit[27]=9;
    auto r=EncodeCombatOutbound(hit);assert(r.status==Status::Ok&&r.bytes[0]==97&&r.bytes[17]==0xff&&r.bytes[20]==0xff&&r.bytes[23]==0x7d&&r.bytes[25]==0x20&&r.bytes[26]==4&&r.bytes[27]==9);
    hit[26]=2;assert(EncodeCombatOutbound(hit).status==Status::Unsupported);
    assert(EncodeCombatOutbound(Packet(32,4)).status==Status::Unsupported);
    std::cout<<"WS combat packet checks passed\n";
}
