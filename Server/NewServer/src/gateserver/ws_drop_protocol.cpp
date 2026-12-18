#include "ws_drop_protocol.h"
#include <algorithm>
#include <utility>
namespace cqyh::ws {
namespace {
using Bytes=std::vector<std::uint8_t>;
std::uint32_t Read(std::span<const std::uint8_t> p,std::size_t n,std::size_t width){
    std::uint32_t v=0;for(std::size_t i=0;i<width;++i)v|=std::uint32_t(p[n+i])<<(8*i);return v;
}
void Put(Bytes& p,std::size_t n,std::uint32_t v,std::size_t width){for(std::size_t i=0;i<width;++i)p[n+i]=static_cast<std::uint8_t>(v>>(8*i));}
Result Bad(){return {Status::Malformed,{}};}
Result No(){return {Status::Unsupported,{}};}
bool ValidRow(std::span<const std::uint8_t> p){
    return p.size()==18 && Read(p,10,4)<=0x7fffffffu && Read(p,14,4)>0 && Read(p,14,4)<=0x7fffffffu;
}
}
Result DecodeDropInbound(std::span<const std::uint8_t> p){
    if(p.size()<2)return Bad();if(Read(p,0,2)!=48)return No();if(p.size()!=7)return Bad();
    // Shipping producer0x140D5CB80 writes DWORD object at2 and pick-mode at6.
    // Preserve the object type bits; native PickUp checks owner/distance/state.
    Bytes b(p.begin(),p.end());Put(b,0,47,2);return {Status::Ok,std::move(b)};
}
Result EncodeDropOutbound(std::span<const std::uint8_t> p,const DropSettings& settings){
    if(p.size()<2)return Bad();const auto id=Read(p,0,2);
    if(id==146){
        if(p.size()!=24||!ValidRow(p.subspan(6,18)))return Bad();
        // Shipping150: length, source,18-byte row, DWORD owner-count, owners[].
        // Native does not carry owner IDs. An empty hint list retains the old
        // native UI behavior; CDrop::OnPickUp remains the ownership authority.
        Bytes b(30,0);Put(b,0,150,2);Put(b,2,30,2);std::copy(p.begin()+2,p.end(),b.begin()+4);
        return {Status::Ok,std::move(b)};
    }
    if(id==147){
        if(p.size()<9||p.size()>65535||Read(p,2,2)!=p.size()||p[4]>1)return Bad();
        const auto count=Read(p,5,4);if(count!=(p.size()-9)/18||(p.size()-9)%18)return Bad();
        for(std::size_t i=0;i<count;++i)if(!ValidRow(p.subspan(9+i*18,18)))return Bad();
        constexpr std::size_t MaxRows=(65535-9)/22;
        Result out{Status::Ok,{}};
        for(std::size_t start=0;start<count||(!count&&!start);){
            const std::size_t rows=std::min<std::size_t>(count-start,MaxRows);
            Bytes b(9+22*rows,0);Put(b,0,151,2);Put(b,2,static_cast<std::uint32_t>(b.size()),2);b[4]=p[4];Put(b,5,static_cast<std::uint32_t>(rows),4);
            for(std::size_t n=0;n<rows;++n){
                std::copy_n(p.begin()+9+(start+n)*18,18,b.begin()+9+n*22);
                // Shipping151's extra DWORD is a UI pickup hint. Native has no
                // per-viewer hint; retain normal selectable display and let GS validate.
                Put(b,9+n*22+18,1,4);
            }
            out.packets.push_back(std::move(b));if(!count)break;start+=rows;
        }
        if(out.packets.size()==1){out.bytes=std::move(out.packets[0]);out.packets.clear();}
        return out;
    }
    if(id==132){
        if(p.size()<9||p.size()>65535||Read(p,2,2)!=p.size())return Bad();
        if(!settings.encodeItemRecord)return No();
        std::size_t used=0;auto record=settings.encodeItemRecord(p.subspan(8),used);
        if(record.status!=Status::Ok)return record;
        if(used!=p.size()-8||!record.packets.empty()||record.bytes.size()<38||record.bytes.size()>65535-8||record.bytes[0]!=15)return Bad();
        // Actual Shipping135 parser0x140D5CBC0 passes packet+8 to the item reader.
        Bytes b(8+record.bytes.size(),0);Put(b,0,135,2);Put(b,2,static_cast<std::uint32_t>(b.size()),2);
        std::copy_n(p.begin()+4,4,b.begin()+4);std::copy(record.bytes.begin(),record.bytes.end(),b.begin()+8);
        return {Status::Ok,std::move(b)};
    }
    if(id==133){
        if(p.size()!=10||Read(p,2,4)>=20||Read(p,6,4)>0x7fffffffu)return Bad();
        Bytes b(p.begin(),p.end());Put(b,0,136,2);return {Status::Ok,std::move(b)};
    }
    return No();
}
}
