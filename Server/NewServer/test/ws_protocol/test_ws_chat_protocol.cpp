#include <Windows.h>
#include "std_type.h"
#include "c2g_message.h"
#include "c2m_message.h"
#include "g2c_message.h"
#include "m2c_message.h"
#include "chat_def.h"
#include "ws_chat_protocol.h"
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iostream>
using namespace cqyh::ws;
using B=std::vector<std::uint8_t>;
constexpr std::uint32_t Screen=static_cast<std::uint32_t>(cctScreen),Scene=static_cast<std::uint32_t>(cctScene),Group=static_cast<std::uint32_t>(cctGroup);
void put(B&b,std::size_t o,std::uint32_t v,unsigned n){for(unsigned i=0;i<n;++i)b[o+i]=static_cast<std::uint8_t>(v>>(i*8));}
std::uint32_t get(const B&b,std::size_t o,unsigned n){std::uint32_t v=0;for(unsigned i=0;i<n;++i)v|=static_cast<std::uint32_t>(b[o+i])<<(i*8);return v;}
B incoming(std::uint32_t channel,std::uint8_t location,B text){B b(9+text.size());put(b,0,131,2);put(b,2,static_cast<std::uint32_t>(b.size()),2);put(b,4,channel,4);b[8]=location;std::copy(text.begin(),text.end(),b.begin()+9);return b;}
B outgoing(bool ms,std::uint32_t channel,std::uint32_t speaker,std::uint8_t location,B text,B name){
    const auto off=ms?offsetof(ExternalMessage::M2C_CHAT_MESSAGE,szMessage):offsetof(ExternalMessage::G2C_CHAT_MESSAGE,szMessage);
    B b(off+text.size()+name.size(),0);put(b,0,ms?ExternalMessage::m2c_chat_message:ExternalMessage::g2c_chat_message,2);put(b,2,static_cast<std::uint32_t>(b.size()),2);
    put(b,ms?8:4,channel,4);put(b,ms?4:8,speaker,4);b[12]=location;
    std::copy(text.begin(),text.end(),b.begin()+off);std::copy(name.begin(),name.end(),b.begin()+off+text.size());return b;
}
int main(){
    unsigned checks=0;auto check=[&](bool b){assert(b);++checks;};
    const B chinese{0xe4,0xbd,0xa0,0xe5,0xa5,0xbd,0};
    auto p=incoming(Screen,cltNormal,chinese);auto r=DecodeChatInbound(p);
    check(r.status==Status::Ok);check(get(r.bytes,0,2)==ExternalMessage::c2g_chat_message);
    check(B(r.bytes.begin()+9,r.bytes.end())==chinese);
    auto gm=DecodeChatInbound(incoming(Screen,cltNormal,{'.','g','i','v','e','a','l','l','s','k','i','l','l',0}));
    check(gm.status==Status::Ok&&get(gm.bytes,0,2)==ExternalMessage::c2m_gm_command);
    check(get(gm.bytes,2,2)==gm.bytes.size());
    check(B(gm.bytes.begin()+offsetof(ExternalMessage::C2M_GM_COMMAND,szGMCommand),gm.bytes.end())==B({'g','i','v','e','a','l','l','s','k','i','l','l',0}));
    for(auto channel:{Screen,Scene,Group})check(DecodeChatInbound(incoming(channel,cltNormal,{'x',0})).status==Status::Ok);
    check(DecodeChatInbound(incoming(Group,cltTrumpet,{'x',0})).status==Status::Ok);
    check(DecodeChatInbound(incoming(Screen,cltTrumpet,{'x',0})).status==Status::Unsupported);
    check(DecodeChatInbound(incoming(123,cltNormal,{'x',0})).status==Status::Unsupported);
    check(DecodeChatInbound(incoming(Screen,1,{0})).status==Status::Malformed);
    check(DecodeChatInbound(incoming(Screen,1,{'x'})).status==Status::Malformed);
    check(DecodeChatInbound(incoming(Screen,1,{'x',0,'y',0})).status==Status::Malformed);
    for(auto invalid:{B{0xc0,0x80,0},B{0xed,0xa0,0x80,0},B{0xf4,0x90,0x80,0x80,0},B{0xe4,0xbd,0}})
        check(DecodeChatInbound(incoming(Screen,1,invalid)).status==Status::Malformed);
    B maximum(257,'x');maximum.back()=0;check(DecodeChatInbound(incoming(Screen,1,maximum)).status==Status::Ok);
    maximum.insert(maximum.begin(),'x');check(DecodeChatInbound(incoming(Screen,1,maximum)).status==Status::Malformed);
    p[2]--;check(DecodeChatInbound(p).status==Status::Malformed);
    check(DecodeChatInbound(B{1,0}).status==Status::Unsupported);
    ChatSettings cfg;cfg.roleLevel=[](std::uint32_t id)->std::optional<std::int32_t>{if(id==31)return 27;return {};};
    for(bool ms:{false,true})for(auto channel:{Screen,Scene,Group}){
        auto b=outgoing(ms,channel,31,1,chinese,{'n',0});r=EncodeChatOutbound(b,cfg);
        check(r.status==Status::Ok);check(get(r.bytes,0,2)==(channel==Screen?179u:541u));
        check(get(r.bytes,4,4)==(channel==Screen?channel:31));check(get(r.bytes,8,4)==(channel==Screen?31:channel));
        check(get(r.bytes,12,4)==1&&get(r.bytes,16,4)==27);check(B(r.bytes.begin()+20,r.bytes.end())==B({0xe4,0xbd,0xa0,0xe5,0xa5,0xbd,0,'n',0}));
        check(get(r.bytes,2,2)==r.bytes.size());
    }
    auto b=outgoing(false,Screen,31,1,{'x',0},{'n',0});
    check(EncodeChatOutbound(b,{}).status==Status::Unsupported);
    check(EncodeChatOutbound(outgoing(false,Screen,32,1,{'x',0},{'n',0}),cfg).status==Status::Unsupported);
    check(EncodeChatOutbound(outgoing(false,Screen,31,1,{'x',0},{'n'}),cfg).status==Status::Malformed);
    check(EncodeChatOutbound(outgoing(false,Screen,31,1,{'x',0},{'n',0,'z',0}),cfg).status==Status::Malformed);
    b[12]|=16;check(EncodeChatOutbound(b,cfg).status==Status::Unsupported);
    r=EncodeChatOutbound(outgoing(true,0,0,1,{'x',0},{0}),{});check(r.status==Status::Ok&&get(r.bytes,16,4)==0&&get(r.bytes,0,2)==541);
    for(std::size_t len=0;len<9;++len)check(DecodeChatInbound(B(len,0)).status!=Status::Ok);
    std::cout<<checks<<" chat checks passed; native IDs "<<ExternalMessage::c2g_chat_message<<'/'<<ExternalMessage::g2c_chat_message<<'/'<<ExternalMessage::m2c_chat_message<<", text offsets "<<offsetof(ExternalMessage::G2C_CHAT_MESSAGE,szMessage)<<'/'<<offsetof(ExternalMessage::M2C_CHAT_MESSAGE,szMessage)<<'\n';
}


