#include "ws_mount_protocol.h"
#include "mount_selection_policy.h"
#include <algorithm>
#include <utility>
namespace cqyh::ws {
namespace {
using Bytes=std::vector<std::uint8_t>;
unsigned W(std::span<const std::uint8_t> p, std::size_t n=0) { return p[n] | (unsigned(p[n+1])<<8); }
void Put(Bytes& b,std::size_t n,unsigned v) { b[n]=std::uint8_t(v); b[n+1]=std::uint8_t(v>>8); }
Result Bad() { return {Status::Malformed,{}}; }
Result Map(std::span<const std::uint8_t> p,unsigned id) { Bytes b(p.begin(),p.end()); Put(b,0,id); return {Status::Ok,std::move(b)}; }
Result List(const MountState& s) {
    const std::size_t slots = s.sixSoulSlots ? 6 : 5;
    const std::size_t ownedOffset = 4 + slots * 2;
    Bytes b(ownedOffset + s.owned.size() * 2, 0);
    Put(b,0,28); Put(b,2,unsigned(b.size()));
    for(std::size_t i=0;i<slots;++i) Put(b,4+i*2,s.souls[i]);
    for(std::size_t i=0;i<s.owned.size();++i) Put(b,ownedOffset+i*2,s.owned[i]);
    return {Status::Ok,std::move(b)};
}
}
Result EncodeMountOutbound(std::span<const std::uint8_t> p,MountState& s) {
    if(p.size()<2) return Bad();
    switch(W(p)) {
    case 28:
        if(p.size()<4 || p.size()>259 || W(p,2)!=p.size()) return Bad();
        {
            std::array<bool,256> seen{};
            for(auto id:p.subspan(4)) {
                if(!id || seen[id])return Bad();
                seen[id]=true;
            }
        }
        s.owned.assign(p.begin()+4,p.end()); s.haveList=true; return List(s);
    case 141: {
        if(p.size()!=6 || !W(p,2) || p[4] || p[5] || W(p,2)>255 || !s.role) return Bad();
        const auto id=p[2];
        if(std::find(s.owned.begin(),s.owned.end(),id)==s.owned.end()) s.owned.push_back(id);
        Bytes b(7,0); Put(b,0,144); for(unsigned i=0;i<4;++i)b[2+i]=std::uint8_t(s.role>>(8*i)); b[6]=id; return {Status::Ok,std::move(b)};
    }
    case 142: if(p.size()!=7 || !p[6]) return Bad(); return Map(p,145);
    case 143: if(p.size()!=6) return Bad(); return Map(p,146);
    case 183: {
        if(p.size()!=13) return Bad();
        if(p[2]!=1 || W(p,3)!=cqyh::mount::SelectedRoleVariable) return {Status::Unsupported,{}};
        const auto role=std::uint32_t(W(p,5)) | (std::uint32_t(W(p,7))<<16);
        if(!s.role || role!=s.role || p[10] || p[11] || p[12]) return Bad();
        return {Status::Ok,Bytes{61,1,p[9]}}; // WS317 selected mount acknowledgment.
    }
    case 294:
        if(p.size()!=10) return Bad();
        std::copy(p.begin()+2,p.end(),s.souls.begin());
        // GS sends the owned list at login before soul state. Do not invent ownership.
        if(!s.haveList) return {Status::Ok,{}};
        return List(s);
    default: return {Status::Unsupported,{}};
    }
}
Result DecodeMountInbound(std::span<const std::uint8_t> p) {
    if(p.size()<2) return Bad();
    if(W(p)==218) {
        if(p.size()!=3) return Bad();
        Bytes b(14,0); Put(b,0,199); b[2]=3; b[6]=p[2];
        return {Status::Ok,std::move(b)};
    }
    if(W(p)==219) {
        // Shipping 0x140D35210: slot byte followed by a complete WORD mount ID.
        if(p.size()!=5 || p[2]>=6 || W(p,3)>63) return Bad();
        Bytes b(14,0); Put(b,0,199); b[2]=W(p,3)?1:2; b[6]=p[2]; b[10]=p[3];
        return {Status::Ok,std::move(b)};
    }
    return {Status::Unsupported,{}};
}
}
