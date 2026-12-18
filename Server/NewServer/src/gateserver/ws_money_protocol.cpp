#include "ws_money_protocol.h"
#include <utility>
namespace cqyh::ws {
namespace {
using Bytes=std::vector<std::uint8_t>;
constexpr std::size_t Count=20;
constexpr std::uint64_t MaxMoney=1000000000000ull;
std::uint64_t Read(std::span<const std::uint8_t> p,std::size_t off,std::size_t len) {
    std::uint64_t v=0;for(std::size_t i=0;i<len;++i)v|=std::uint64_t(p[off+i])<<(i*8);return v;
}
void Put(Bytes& b,std::size_t off,std::uint64_t v,std::size_t len) {
    for(std::size_t i=0;i<len;++i)b[off+i]=static_cast<std::uint8_t>(v>>(i*8));
}
Result Bad(){return {Status::Malformed,{}};}
Result No(){return {Status::Unsupported,{}};}
Result WithYuanbao(Bytes wallet,std::uint64_t balance){
    // WS bag/mall listeners consume657 separately from generic148/149.
    // Never truncate wider balances: preserve the original64-bit wallet packet.
    if(balance>0xffffffffull)return {Status::Ok,std::move(wallet)};
    Bytes ingots(6,0);Put(ingots,0,657,2);Put(ingots,2,balance,4);
    Result result{Status::Ok,{}};result.packets.push_back(std::move(wallet));
    result.packets.push_back(std::move(ingots));return result;
}

}
Result EncodeMoneyOutbound(std::span<const std::uint8_t> p) {
    if(p.size()<2)return Bad();
    switch(Read(p,0,2)) {
    case 145: { // G2C_MONEY_CHANGE: actual Shipping149 has the same field widths.
        if(p.size()!=30)return Bad();
        const auto type=Read(p,2,4);if(type>=Count)return No();
        if(Read(p,6,8)>MaxMoney)return Bad();
        Bytes b(p.begin(),p.end());Put(b,0,149,2);
        if(type==3)return WithYuanbao(std::move(b),Read(p,6,8));
        return {Status::Ok,std::move(b)};
    }
    case 144: { // G2C_SYNC_MONEY; count20,48 bytes per type, trailing policy byte.
        if(p.size()!=2+Count*48+1||p.back()>1)return Bad();
        for(std::size_t type=0;type<Count;++type)if(Read(p,2+type*8,8)>MaxMoney)return Bad();
        // Shipping148 derives row count from (length-5)/48 and caps at20.
        // IDs0..19 match client slots; added balances persist in a validated DB tail.
        Bytes b(5+Count*48,0);Put(b,0,148,2);Put(b,2,b.size(),2);b[4]=p.back();
        for(std::size_t type=0;type<Count;++type) {
            const auto row=5+type*48;
            Put(b,row,Read(p,2+type*8,8),8);
            Put(b,row+8,Read(p,2+Count*8+type*8,8),8);
            for(std::size_t i=0;i<8;++i)
                Put(b,row+16+i*4,Read(p,2+Count*16+Count*4*i+type*4,4),4);
        }
        return WithYuanbao(std::move(b),Read(p,2+3*8,8));
    }
    default:return No();
    }
}
}
