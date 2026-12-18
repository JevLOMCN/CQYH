#include <Windows.h>
#include "std_type.h"
#include "g2c_message.h"
#include "c2g_message.h"
#include "item_def.h"
#include "error_def.h"
#include "ws_inventory_protocol.h"
#include <algorithm>
#include <cassert>
#include <iostream>
using namespace cqyh::ws;
using B=std::vector<std::uint8_t>;
void put(B& b,std::size_t o,std::uint32_t v,unsigned n){for(unsigned i=0;i<n;++i)b[o+i]=static_cast<std::uint8_t>(v>>(8*i));}
int main(){
    unsigned checks=0,calls=0;auto check=[&](bool b){assert(b);++checks;};
    for(unsigned container=0;container<CONSLOT_COUNT;++container){
        B p{70,0,static_cast<std::uint8_t>(container),255,0x19,0x52,0,0};
        auto r=DecodeInventoryInbound(p);put(p,0,ExternalMessage::c2g_rune_item,2);
        check(r.status==Status::Ok&&r.bytes==p);
    }
    for(unsigned length=2;length<12;++length){
        B p(length,0);p[0]=70;
        if(length>=8){p[4]=1;}
        check(DecodeInventoryInbound(p).status==(length==8?Status::Ok:Status::Malformed));
    }
    check(DecodeInventoryInbound(B{70,0,CONSLOT_COUNT,0,0x19,0x52,0,0}).status==Status::Malformed);
    check(DecodeInventoryInbound(B{70,0,1,0,0,0,0,0}).status==Status::Malformed);
    check(DecodeInventoryInbound(B{70,0,1,0,0,0,0,128}).status==Status::Malformed);
    check(DecodeInventoryInbound(B{70,0,1,0,255,255,255,127}).status==Status::Ok);
    auto equip=DecodeInventoryInbound(B{44,0,1,7,0,0});
    auto organize=DecodeInventoryInbound(B{58,0,1});
    check(organize.status==Status::Ok&&organize.bytes==B({57,0,1}));
    check(equip.status==Status::Ok&&equip.bytes==B({43,0,1,7,0,0}));
    auto unequip=DecodeInventoryInbound(B{44,0,0,0,1,7});
    check(unequip.status==Status::Ok&&unequip.bytes==B({43,0,0,0,1,7}));
    for(unsigned src=0;src<8;++src)for(unsigned dst=0;dst<8;++dst){
        auto move=DecodeInventoryInbound(B{44,0,static_cast<std::uint8_t>(src),255,static_cast<std::uint8_t>(dst),254});
        check(move.status==Status::Ok&&move.bytes==B({43,0,static_cast<std::uint8_t>(src),255,static_cast<std::uint8_t>(dst),254}));
    }
    for(unsigned n=0;n<11;++n){B p(n);if(n>=2)p[0]=44;check(DecodeInventoryInbound(p).status==(n==6?Status::Ok:Status::Malformed));}
    check(DecodeInventoryInbound(B{44,0,8,0,1,0}).status==Status::Malformed);
    check(DecodeInventoryInbound(B{44,0,1,0,8,0}).status==Status::Malformed);
    check(DecodeInventoryInbound(B{43,0,1,0,0,0}).status==Status::Unsupported);
    check(DecodeInventoryInbound(B{45,0,1,0,0,0}).status==Status::Malformed);
    for(unsigned c=0;c<8;++c){auto used=DecodeInventoryInbound(B{45,0,static_cast<std::uint8_t>(c),7});check(used.status==Status::Ok&&used.bytes==B({44,0,static_cast<std::uint8_t>(c),7}));}
    check(DecodeInventoryInbound(B{45,0,8,0}).status==Status::Malformed);
    check(DecodeInventoryInbound(B{45,0,1}).status==Status::Malformed);
    B native(32,0);put(native,0,ExternalMessage::g2c_item_change,2);put(native,2,32,2);native[4]=3;native[4+13]=1;native[4+14]=7;
    B wireRecord(38,0);wireRecord[0]=15;wireRecord[13]=1;wireRecord[14]=7;
    InventorySettings cfg;cfg.encodeItemRecord=[&](std::span<const std::uint8_t> record,std::size_t& used){++calls;check(record.size()==28&&record[0]==3&&record[13]==1&&record[14]==7);used=28;return Result{Status::Ok,wireRecord};};
    auto r=EncodeInventoryOutbound(native,cfg);check(r.status==Status::Ok&&r.bytes.size()==42&&r.bytes[0]==128&&r.bytes[2]==42);
    check(B(r.bytes.begin()+4,r.bytes.end())==wireRecord&&calls==1);
    check(EncodeInventoryOutbound(native,{}).status==Status::Unsupported);
    // Stack changes and newly added items both carry exactly one real ItemInfo;
    // the wrapper preserves the converter's stack field instead of adding it.
    wireRecord[15]=17;r=EncodeInventoryOutbound(native,cfg);check(r.bytes[4+15]==17);
    auto malformed=native;malformed[2]--;check(EncodeInventoryOutbound(malformed,cfg).status==Status::Malformed);
    for(std::size_t n=2;n<32;++n){B b(native.begin(),native.begin()+n);check(EncodeInventoryOutbound(b,cfg).status==Status::Malformed);}
    cfg.encodeItemRecord=[](auto,std::size_t& used){used=27;return Result{Status::Ok,B(38,15)};};check(EncodeInventoryOutbound(native,cfg).status==Status::Malformed);
    cfg.encodeItemRecord=[](auto,std::size_t& used){used=28;return Result{Status::Unsupported,{}};};check(EncodeInventoryOutbound(native,cfg).status==Status::Unsupported);
    cfg.encodeItemRecord=[](auto,std::size_t& used){used=28;return Result{Status::Ok,B(38,0)};};check(EncodeInventoryOutbound(native,cfg).status==Status::Malformed);
    cfg.encodeItemRecord=[](auto,std::size_t& used){used=28;return Result{Status::Ok,B(65532,15)};};check(EncodeInventoryOutbound(native,cfg).status==Status::Malformed);
    for(unsigned c=0;c<CONSLOT_COUNT;++c){
        B b{0,0,static_cast<std::uint8_t>(c),255};put(b,0,ExternalMessage::g2c_item_delete,2);r=EncodeInventoryOutbound(b,{});
        check(r.status==Status::Ok&&r.bytes==B({130,0,static_cast<std::uint8_t>(c),255}));
    }
    B del{0,0,CONSLOT_COUNT,0};put(del,0,ExternalMessage::g2c_item_delete,2);check(EncodeInventoryOutbound(del,{}).status==Status::Malformed);
    B swap{0,0,1,4,2,8};put(swap,0,ExternalMessage::g2c_item_swap,2);r=EncodeInventoryOutbound(swap,{});check(r.bytes==B({129,0,1,4,2,8}));
    swap[4]=255;check(EncodeInventoryOutbound(swap,{}).status==Status::Malformed);
    B dur{0,0,0,2,0x78,0x56,0x34,0x12};put(dur,0,ExternalMessage::g2c_equip_dur_change,2);r=EncodeInventoryOutbound(dur,{});check(r.bytes==B({143,0,0,2,0x78,0x56,0x34,0x12}));
    dur[7]=255;check(EncodeInventoryOutbound(dur,{}).status==Status::Malformed);
    check(EncodeInventoryOutbound(B{1,0},{}).status==Status::Unsupported);check(EncodeInventoryOutbound(B{},{}).status==Status::Malformed);
    B ack(3,0);put(ack,0,ExternalMessage::g2c_rune_item,2);ack[2]=errSuccess;
    RuneRefinementState refinement,other;
    InventorySettings resultCfg{};resultCfg.refinement=&refinement;
    check(EncodeInventoryOutbound(ack,resultCfg).status==Status::Unsupported);
    B refined(51,0);refined[0]=15;refined[13]=1;refined[14]=7;
    put(refined,24,0x100,2);put(refined,26,3,4); // byte plus one optional ushort
    put(refined,37,3,2);put(refined,43,32011,2);put(refined,45,32151,2);
    resultCfg.encodeItemRecord=[&](auto,std::size_t& used){used=28;return Result{Status::Ok,refined};};
    refinement.Request(1,8);check(EncodeInventoryOutbound(native,resultCfg).status==Status::Ok);
    check(!refinement.ready&&EncodeInventoryOutbound(ack,resultCfg).status==Status::Unsupported);
    refinement.Request(1,7);check(EncodeInventoryOutbound(native,resultCfg).status==Status::Ok&&refinement.ready);
    InventorySettings otherCfg{};otherCfg.refinement=&other;
    check(EncodeInventoryOutbound(ack,otherCfg).status==Status::Unsupported);
    auto confirmed=EncodeInventoryOutbound(ack,resultCfg);B expected{255,0,0,0,0,0};put(expected,2,32011,2);put(expected,4,32151,2);
    check(confirmed.status==Status::Ok&&confirmed.bytes==expected&&!refinement.pending);
    check(EncodeInventoryOutbound(ack,resultCfg).status==Status::Unsupported);
    refinement.Request(1,7);EncodeInventoryOutbound(native,resultCfg);ack[2]=0;
    check(EncodeInventoryOutbound(ack,resultCfg).status==Status::Unsupported&&!refinement.pending);ack[2]=errSuccess;
    refinement.Request(1,7);refined.resize(44);EncodeInventoryOutbound(native,resultCfg);
    check(!refinement.ready&&EncodeInventoryOutbound(ack,resultCfg).status==Status::Unsupported);
    check(EncodeInventoryOutbound(B{ack[0],ack[1]},resultCfg).status==Status::Malformed);
    // Reforge must complete both outcomes without inventing inventory records.
    B forge(10,0);put(forge,0,198,2);
    for(unsigned type=0;type<=10;++type){put(forge,2,type,4);auto request=DecodeInventoryInbound(forge);check(request.status==Status::Ok&&request.bytes.size()==10);check(request.bytes[0]==(ExternalMessage::c2g_gamble_advance&255));}
    put(forge,2,11,4);check(DecodeInventoryInbound(forge).status==Status::Unsupported);
    put(forge,2,0,4);put(forge,6,3,4);check(DecodeInventoryInbound(forge).status==Status::Unsupported);
    forge.resize(9);check(DecodeInventoryInbound(forge).status==Status::Malformed);
    B result(10,0);put(result,0,ExternalMessage::g2c_gamble,2);
    auto failedForge=EncodeInventoryOutbound(result,{});check(failedForge.status==Status::Ok&&failedForge.bytes==B({37,1,0,0,0,0,0,0,0,0,0,0,0,0}));
    put(result,2,1,4);put(result,6,12345,4);auto wonForge=EncodeInventoryOutbound(result,{});check(wonForge.status==Status::Ok&&wonForge.bytes.size()==14&&wonForge.bytes[10]==8&&wonForge.bytes[6]==57);
    put(result,6,0,4);check(EncodeInventoryOutbound(result,{}).status==Status::Malformed);
    std::cout<<checks<<" inventory checks passed; native change/swap/delete/dur="<<ExternalMessage::g2c_item_change<<'/'<<ExternalMessage::g2c_item_swap<<'/'<<ExternalMessage::g2c_item_delete<<'/'<<ExternalMessage::g2c_equip_dur_change<<'\n';
}
