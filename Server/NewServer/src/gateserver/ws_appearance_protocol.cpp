#include <Windows.h>
#include "std_type.h"
#include "g2c_message.h"
#include "ws_appearance_protocol.h"
#include "ws_wushuang_protocol.h"
#include "PrivilegeExpirySnapshot.h"
#include <cstring>
#include <algorithm>
namespace cqyh::ws {
namespace {
using Bytes=std::vector<std::uint8_t>;
void Put(Bytes& b,std::size_t at,std::uint32_t v,unsigned count){for(unsigned i=0;i<count;++i)b[at+i]=static_cast<std::uint8_t>(v>>(8*i));}
unsigned Get(std::span<const std::uint8_t> b,unsigned at,unsigned count){unsigned n=0;for(unsigned i=0;i<count;++i)n|=unsigned(b[at+i])<<(8*i);return n;}
}
Result EncodeAppearanceOutbound(std::span<const std::uint8_t> p,const AppearanceSettings& settings){
    if(p.size()<2)return {Status::Malformed,{}};
    const auto id=static_cast<std::uint16_t>(p[0]|(static_cast<unsigned>(p[1])<<8));
    if(id!=ExternalMessage::g2c_wing_info)return {Status::Unsupported,{}};
    ExternalMessage::G2C_WING_INFO native{};
    if(p.size()!=sizeof(native))return {Status::Malformed,{}};std::memcpy(&native,p.data(),sizeof(native));
    // Reference WS27 stores level as uint16; never truncate a native level/mask.
    if(native.nWingLevel<0||native.nWingLevel>65535||native.byUpgraded>1||(native.dwOwnedMask>>kNativeWingIdBits)!=0)return {Status::Malformed,{}};
    if(native.wCurrentWing){
        const int bit=static_cast<int>(native.wCurrentWing)-kNativeWingIdBase;
        if(bit<0||bit>=kNativeWingIdBits||!(native.dwOwnedMask&(1u<<bit)))return {Status::Malformed,{}};
    }
    unsigned count=0;for(unsigned bit=0;bit<kNativeWingIdBits;++bit)if(native.dwOwnedMask&(1u<<bit))++count;
    Bytes b(14+count*2,0);Put(b,0,27,2);Put(b,2,static_cast<std::uint32_t>(b.size()),2);
    // Actual reference payload: int32 enabled, int32 current form, uint16 level, uint16[] owned forms.
    Put(b,4,settings.wingSystemEnabled?1:0,4);Put(b,8,native.wCurrentWing,4);Put(b,12,static_cast<std::uint32_t>(native.nWingLevel),2);
    std::size_t at=14;for(unsigned bit=0;bit<kNativeWingIdBits;++bit)if(native.dwOwnedMask&(1u<<bit)){Put(b,at,kNativeWingIdBase+bit,2);at+=2;}
    // Upgraded is a native animation hint, not an invented reference field. The real new level is synchronized above.
    return {Status::Ok,std::move(b)};
}
Result DecodeAppearanceInbound(std::span<const std::uint8_t> p){
    if(p.size()<2)return {Status::Malformed,{}};
    if(Get(p,0,2)!=906)return {Status::Unsupported,{}};
    if(p.size()<6||Get(p,2,2)!=p.size())return {Status::Malformed,{}};
    const auto op=Get(p,4,2);unsigned length=0;
    switch(op){case 525:length=2;break; // Companion-only snapshot request
    case 371:case 373:
        if(p.size()!=10||Get(p,6,4)<1||Get(p,6,4)>2)return {Status::Malformed,{}};
        length=6;break;
    case 89:length=20;break;case 294:length=10;break;case 295:case 297:case 523:length=6;break;case 293:case 296:case 340:length=2;break;case 524:length=7;break;case 306:case 307:case 308:case 309:case 310:if(!wushuang::Up(p.subspan(4)))return {Status::Malformed,{}};length=unsigned(p.size()-4);break;default:return {Status::Malformed,{}};}
    if(p.size()!=length+4||(op==297&&Get(p,6,4)>1)||(op==524&&(Get(p,6,4)>2||p[10]>1)))return {Status::Malformed,{}};
    Bytes b(p.size()+2,0);Put(b,0,511,2);Put(b,2,b.size(),2);Put(b,4,906,2);std::copy(p.begin()+4,p.end(),b.begin()+6);return {Status::Ok,std::move(b)};
}
Result EncodeAppearanceCarrier(std::span<const std::uint8_t> p){
    if(p.size()<2)return {Status::Malformed,{}};
    if(Get(p,0,2)!=511)return {Status::Unsupported,{}};
    if(p.size()<6||Get(p,2,2)!=p.size())return {Status::Malformed,{}};
    if(Get(p,4,2)!=907)return {Status::Unsupported,{}};
    if(p.size()<8)return {Status::Malformed,{}};
    const auto target=Get(p,6,2);const auto body=p.subspan(8);
    bool valid=false;
    if(target==78||target==406||target==407||target==408)valid=wushuang::Down(target,body);
    else if(target==434||target==435){
        if(body.size()<8||Get(body,0,2)!=target)return {Status::Malformed,{}};
        if(target==434)valid=body.size()==8;
        else valid=Get(body,2,2)==body.size()&&Get(body,4,4)<=2&&body.size()==8+6*Get(body,4,4);
        unsigned mask=0;
        for(unsigned i=target==434?2:8;valid&&i<body.size();i+=6){
            unsigned slot=Get(body,i,2),level=Get(body,i+2,2);
            valid=slot>=1&&slot<=2&&!(mask&(1u<<slot))&&level>=1&&level<=3&&Get(body,i+4,2)<=1;
            if(valid)mask|=1u<<slot;
        }
    }
    else if(target==274)valid=body.size()==2&&Get(body,0,2)==274;
    else if(target==392&&body.size()>=28){const auto count=Get(body,24,4);valid=count<=31&&body.size()==28+count*4;}
    else if(target==393)valid=body.size()==8&&Get(body,0,4)!=0;
    else if(target==395)valid=body.size()==4&&Get(body,0,4)>=39501&&Get(body,0,4)<=39526;
    else if(target==387)valid=body.size()==4&&Get(body,0,4)<=10000;
    else if(target==389)valid=body.size()==4&&Get(body,0,4)<=1;
    else if(target==437&&body.size()==12){
        const auto npc=Get(body,0,4),owner=Get(body,4,4),expires=Get(body,8,4);
        valid=(npc>>28)==1&&(npc&0x0fffffff)!=0&&(owner>>28)==0&&((owner==0)==(expires==0))&&expires<=0x7fffffffu;
    }
    else if(target==752){privilege_expiry::View value;valid=privilege_expiry::Parse(body,value);}
    else if(target==743)valid=body.size()==12&&Get(body,2,2)&&Get(body,4,2)&&Get(body,6,2)==1;
    else if(target==744&&body.size()>=4){
        const auto count=Get(body,0,4);valid=count<=512&&body.size()==4+count*12;
        if(valid)for(unsigned at=4;at<body.size();at+=12)
            if(!Get(body,at+2,2)||!Get(body,at+4,2)||Get(body,at+6,2)!=1){valid=false;break;}
    }
    else if(target==419&&body.size()>=436){const auto count=Get(body,432,4);valid=Get(body,0,2)==419&&Get(body,2,2)==body.size()&&Get(body,4,4)<=100&&count<=100&&body.size()==436+count*8;}
    else if(target==420)valid=body.size()==18&&Get(body,0,2)==420&&Get(body,2,4)!=0;
    if(!valid)return {Status::Malformed,{}};
    Bytes b(p.size()-2,0);Put(b,0,907,2);Put(b,2,b.size(),2);std::copy(p.begin()+6,p.end(),b.begin()+4);return {Status::Ok,std::move(b)};
}
}
