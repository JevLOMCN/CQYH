#include <Windows.h>
#include "std_type.h"
#include "c2g_message.h"
#include "c2m_message.h"
#include "g2c_message.h"
#include "m2c_message.h"
#include "chat_def.h"
#include "ws_chat_metadata.h"
#include "ws_chat_protocol.h"
#include <algorithm>
#include <cstddef>

namespace cqyh::ws {
namespace {
using Bytes=std::vector<std::uint8_t>;
std::uint32_t Get(std::span<const std::uint8_t> b,std::size_t o,unsigned n){
    std::uint32_t v=0;for(unsigned i=0;i<n;++i)v|=static_cast<std::uint32_t>(b[o+i])<<(8*i);return v;
}
void Put(Bytes& b,std::size_t o,std::uint32_t v,unsigned n){
    for(unsigned i=0;i<n;++i)b[o+i]=static_cast<std::uint8_t>(v>>(8*i));
}
Result Bad(){return {Status::Malformed,{}};}
Result No(){return {Status::Unsupported,{}};}
bool Utf8(std::span<const std::uint8_t> b){
    for(std::size_t i=0;i<b.size();){
        auto c=b[i++];if(c<0x80)continue;
        unsigned n;std::uint32_t cp,min;
        if(c>=0xc2&&c<=0xdf){n=1;cp=c&31;min=0x80;}
        else if(c>=0xe0&&c<=0xef){n=2;cp=c&15;min=0x800;}
        else if(c>=0xf0&&c<=0xf4){n=3;cp=c&7;min=0x10000;}
        else return false;
        if(b.size()-i<n)return false;
        while(n--){auto x=b[i++];if((x&0xc0)!=0x80)return false;cp=(cp<<6)|(x&63);}
        if(cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return false;
    }return true;
}
bool Frame(std::span<const std::uint8_t> b){return b.size()>=4&&b.size()<=65535&&Get(b,2,2)==b.size();}
bool Text(std::span<const std::uint8_t> b){return !b.empty()&&b.back()==0&&
    std::find(b.begin(),b.end()-1,0)==b.end()-1&&Utf8(b.first(b.size()-1));}
}

Result DecodeChatInbound(std::span<const std::uint8_t> p){
    if(p.size()<2)return Bad();
    if(Get(p,0,2)==529){
        constexpr std::size_t prefix=sizeof(ExternalMessage::C2M_CHAT_MESSAGE);
        static_assert(prefix==8);
        if(!Frame(p)||p.size()<prefix+2||p.size()>prefix+MAX_CHAT_MESSAGE_LEN)return Bad();
        const auto target=Get(p,4,4),kind=target>>28;const auto body=p.subspan(prefix);
        if(kind!=0&&kind!=6&&kind!=7)return No();
        if(target==0){
            // Named whisper contains message\0 followed by targetName\0.
            const auto end=std::find(body.begin(),body.end(),0);if(end==body.end())return Bad();
            const auto n=std::size_t(end-body.begin())+1;
            if(n<2||n>=body.size()||body.size()-n>ROLE_NAME_LEN||!Text(body.first(n))||!Text(body.subspan(n)))return Bad();
        }else if(!Text(body))return Bad();
        Bytes b(p.begin(),p.end());Put(b,0,ExternalMessage::c2m_chat_message,2);return {Status::Ok,std::move(b)};
    }
    if(Get(p,0,2)!=131)return No();
    constexpr std::size_t text=offsetof(ExternalMessage::C2G_CHAT_MESSAGE,szMessage);
    static_assert(text==9);
    if(!Frame(p)||p.size()<text+2||p.size()>text+MAX_CHAT_MESSAGE_LEN+1||!Text(p.subspan(text)))return Bad();
    const auto target=Get(p,4,4);const auto location=p[8];
    // Route through the existing GS permission/cost/mute/rate-limit handler.
    // Social/private/team/guild use separate native business and are not guessed.
    if(target!=cctScreen&&target!=cctScene&&target!=cctGroup)return No();
    if((target==cctGroup&&location!=cltNormal&&location!=cltTrumpet)||
       (target!=cctGroup&&location!=cltNormal))return No();
    if(p[text]=='.' && p[text+1]!=0){
        constexpr auto prefix=offsetof(ExternalMessage::C2M_GM_COMMAND,szGMCommand);
        const auto command=p.subspan(text+1);
        Bytes b(prefix+command.size(),0);
        Put(b,0,ExternalMessage::c2m_gm_command,2);Put(b,2,static_cast<std::uint32_t>(b.size()),2);
        std::copy(command.begin(),command.end(),b.begin()+prefix);
        return {Status::Ok,std::move(b)};
    }
    Bytes b(p.begin(),p.end());Put(b,0,ExternalMessage::c2g_chat_message,2);return {Status::Ok,std::move(b)};
}

Result EncodeChatOutbound(std::span<const std::uint8_t> p,const ChatSettings& settings){
    if(p.size()<2)return Bad();const auto id=Get(p,0,2);
    const bool gs=id==ExternalMessage::g2c_chat_message,ms=id==ExternalMessage::m2c_chat_message;
    if(!gs&&!ms)return No();
    constexpr std::size_t gsText=offsetof(ExternalMessage::G2C_CHAT_MESSAGE,szMessage);
    constexpr std::size_t msText=offsetof(ExternalMessage::M2C_CHAT_MESSAGE,szMessage);
    const auto text=gs?gsText:msText;
    if(!Frame(p)||p.size()<text+2||p.size()-text>65535-20)return Bad();
    const auto target=Get(p,gs?4:8,4),speaker=Get(p,gs?8:4,4);
    const auto location=static_cast<std::uint8_t>(p[12]&15);
    // Native GM is a separate bit, not an invalid location. WS displays the
    // real text at the same location; do not forward allocator/bitfield bytes.
    if((p[12]&0xe0)!=0)return No();
    // Unused native bitfield allocation bytes are not semantic fields. Never
    // forward them (GS writers do not necessarily initialize that storage).
    const auto strings=p.subspan(text);
    auto nul=std::find(strings.begin(),strings.end(),0);
    if(nul==strings.end())return Bad();
    const auto messageSize=static_cast<std::size_t>(nul-strings.begin())+1;
    const auto name=strings.subspan(messageSize);
    if(messageSize>MAX_CHAT_MESSAGE_LEN+1||name.size()>USER_NAME_LEN+1||
       !Text(strings.first(messageSize))||!Text(name))return Bad();
    const auto kind=target>>28;
    const bool social=ms&&(kind==0||kind==6||kind==7);
    if(!social&&target!=cctScreen&&target!=cctScene&&target!=cctGroup&&speaker!=CHAT_SYSTEM_ID)return No();
    if(location<cltNormal||location>=cltTotal)return No();
    std::int32_t level=0;
    // A system message has no character level. For player speech use actual data.
    if(speaker!=CHAT_SYSTEM_ID){
        auto found=ms?cqyh::ws_chat::Level(p.data(),p.size()):std::nullopt;
        if(!found&&settings.roleLevel)found=settings.roleLevel(speaker);
        if(!found||*found<0)return No();level=*found;
    }
    Bytes b(20+strings.size(),0);Put(b,0,target==cctScreen?179:541,2);Put(b,2,static_cast<std::uint32_t>(b.size()),2);
    // Reference nearby179: target,source; social541: source,target.
    Put(b,4,target==cctScreen?target:speaker,4);Put(b,8,target==cctScreen?speaker:target,4);
    Put(b,12,location,4);Put(b,16,static_cast<std::uint32_t>(level),4);
    std::copy(strings.begin(),strings.end(),b.begin()+20);return {Status::Ok,std::move(b)};
}
}
