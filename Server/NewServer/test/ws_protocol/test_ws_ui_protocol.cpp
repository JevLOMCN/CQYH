#include "ws_ui_protocol.h"
#include <Windows.h>
#include "std_type.h"
#include "c2g_message.h"
#include "g2c_message.h"
#include <cassert>
#include <iostream>
using namespace cqyh::ws;
using Bytes=std::vector<std::uint8_t>;
int main() {
    for(unsigned char mode:{0,1,2,3,4,6}){
        auto m=DecodeUiInbound(Bytes{38,0,mode});assert(m.status==Status::Ok);
        assert((m.bytes[0]|unsigned(m.bytes[1])<<8)==ExternalMessage::c2g_change_pk_mode&&m.bytes[2]==mode);
        ExternalMessage::G2C_SYNC_PK_MODE ack{};ack.wMsg=ExternalMessage::g2c_sync_pk_mode;ack.dwRoleID=123;ack.byPkMode=mode;
        auto p=std::span(reinterpret_cast<const unsigned char*>(&ack),sizeof(ack));auto a=EncodeUiOutbound(p);assert(a.status==Status::Ok&&a.bytes==Bytes({110,0,123,0,0,0,mode}));
    }
    for(unsigned char mode:{0,1,2}){auto p=DecodeUiInbound(Bytes{190,0,mode});assert(p.status==Status::Ok&&(p.bytes[0]|unsigned(p.bytes[1])<<8)==ExternalMessage::c2g_change_pet_state&&p.bytes[2]==mode);}
    assert(DecodeUiInbound(Bytes{38,0,5}).status==Status::Unsupported);
    assert(DecodeUiInbound(Bytes{190,0,3}).status==Status::Malformed);
    assert(DecodeUiInbound(Bytes{38,0}).status==Status::Malformed);
    auto stance=DecodeUiInbound(Bytes{40,0,1,1});
    assert(stance.status==Status::Ok&&stance.bytes==Bytes({39,0,1,1}));
    assert(DecodeUiInbound(Bytes{40,0,1}).status==Status::Malformed);
    assert(DecodeUiInbound(Bytes{40,0,2,0}).status==Status::Unsupported);
    auto stanceAck=EncodeUiOutbound(Bytes{104,0,31,0,0,0,1,1});
    assert(stanceAck.status==Status::Ok&&stanceAck.bytes==Bytes({105,0,31,0,0,0,1,1}));
    assert(EncodeUiOutbound(Bytes{104,0,31,0,0,0,2,0}).status==Status::Malformed);
    Bytes direct(15,0);direct[0]=32;direct[2]=0xa0;direct[3]=0x0f;direct[5]=31;
    auto directResult=DecodeUiInbound(direct);assert(directResult.status==Status::Ok&&directResult.bytes[0]==ExternalMessage::c2g_directly_cast_spell&&directResult.bytes[2]==0xa0&&directResult.bytes[5]==31);
    direct.pop_back();assert(DecodeUiInbound(direct).status==Status::Malformed);
    Bytes vars(514);vars[0]=182;vars[99]=0xff;vars[513]=0x80;vars[486]=0xff;vars[490]=0xff;
    auto r=EncodeUiOutbound(vars);assert(r.status==Status::Ok&&r.bytes[0]==186&&r.bytes[99]==255&&r.bytes[513]==128);
    assert(r.bytes[486]==0&&r.bytes[490]==0);
    Bytes blank(514);blank[0]=182;
    r=EncodeUiOutbound(blank);assert(r.status==Status::Ok&&r.bytes[102]==1);
    for(unsigned slot=0;slot<12;++slot) {
        const auto i=103+slot*3;
        assert(r.bytes[i]==0x80&&r.bytes[i+1]==(slot<6?0x70+slot:0x31+slot-6)&&r.bytes[i+2]==slot);
    }
    assert(r.bytes[2]==0&&r.bytes[486]==0&&r.bytes[490]==0);
    // Never replace a real custom key block, even an unknown future version.
    blank[102]=2;blank[150]=0x81;r=EncodeUiOutbound(blank);
    assert(r.bytes[102]==2&&r.bytes[150]==0x81);
    blank[102]=0;r=EncodeUiOutbound(blank);
    assert(r.bytes[102]==1&&r.bytes[150]==0x81); // non-Using padding is preserved
    blank[103]=0x80;r=EncodeUiOutbound(blank);
    assert(r.bytes[102]==0&&r.bytes[103]==0x80); // potential real binding: no silent migration
    blank.assign(514,0);blank[0]=182;blank[2+33*4]=1;
    r=EncodeUiOutbound(blank);assert(r.bytes[102]==1&&r.bytes[103]==0x80&&r.bytes[104]==0x70);
    // Valid function bindings survive; missing bar gets added in free records.
    blank.assign(514,0);blank[0]=182;blank[102]=1;blank[103]=0x80;blank[104]='C';blank[105]=30;
    r=EncodeUiOutbound(blank);assert(r.bytes[103]==0x80&&r.bytes[104]=='C'&&r.bytes[105]==30&&r.bytes[106]==0x80&&r.bytes[107]==0x70);
    blank[104]=0x70;r=EncodeUiOutbound(blank);assert(r.bytes[106]==0); // occupied F1: no overwrite
    blank[104]='C';blank[105]=3;r=EncodeUiOutbound(blank);assert(r.bytes[106]==0); // partial customized bar stays untouched
    blank.assign(514,0);blank[0]=182;blank[102]=1;
    for(unsigned n=0;n<61;++n){const auto i=103+n*3;blank[i]=0x80;blank[i+1]=static_cast<unsigned char>(0x80+n);blank[i+2]=static_cast<unsigned char>(12+n);}
    r=EncodeUiOutbound(blank);
    assert(r.bytes[103]==0x80&&r.bytes[104]==0x80&&r.bytes[105]==12);
    assert(r.bytes[419]==0x80&&r.bytes[420]=='3'&&r.bytes[421]==8); // spill into verified auxiliary block
    blank[419]=0x80;blank[420]=0x70;blank[421]=40;
    r=EncodeUiOutbound(blank);assert(r.bytes[286]==0&&r.bytes[419]==0x80&&r.bytes[420]==0x70); // auxiliary collision blocks migration
    vars.pop_back();assert(EncodeUiOutbound(vars).status==Status::Malformed);
    Bytes role{181,0,10,0,0x34,0x12,0xff,0xff,0xff,0xff};
    r=EncodeUiOutbound(role);assert(r.status==Status::Unsupported&&r.bytes.empty());
    role[2]=9;assert(EncodeUiOutbound(role).status==Status::Malformed);
    Bytes update{183,0,2,0x34,0x12,1,2,3,4,5,6,7,8};
    r=EncodeUiOutbound(update);assert(r.status==Status::Unsupported&&r.bytes.empty());
    Bytes cast{34,0,0x80,0x0c,7,1,1,2,3,4,0x34,0x12,0x78,0x56,0xbc,0x9a};
    r=DecodeUiInbound(Bytes{31,0,1,2,3,4});assert(r.status==Status::Ok&&r.bytes[0]==30&&r.bytes[5]==4);
    r=DecodeUiInbound(cast);assert(r.status==Status::Ok&&r.bytes[0]==33&&r.bytes[4]==7&&r.bytes[5]==1&&r.bytes[10]==0x34&&r.bytes[15]==0x9a);
    cast[5]=0;assert(DecodeUiInbound(cast).bytes[5]==0);
    cast[5]=2;assert(DecodeUiInbound(cast).status==Status::Malformed);cast[5]=1;
    cast.pop_back();assert(DecodeUiInbound(cast).status==Status::Malformed);
    r=DecodeUiInbound(Bytes{33,0,0x80,0x0c});assert(r.status==Status::Ok&&r.bytes[0]==32&&r.bytes[2]==0x80);
    assert(DecodeUiInbound(Bytes{33,0,0,0}).status==Status::Malformed);
    Bytes equip{39,0,16,0x80,0x0c};r=DecodeUiInbound(equip);
    assert(r.status==Status::Ok&&r.bytes[0]==38&&r.bytes[2]==13&&r.bytes[4]==12);
    equip[2]=31;r=DecodeUiInbound(equip);assert(r.status==Status::Ok&&r.bytes[2]==28);
    equip[2]=32;assert(DecodeUiInbound(equip).status==Status::Unsupported);
    Bytes ack{99,0,16,0x80,0x0c,2,3};r=EncodeUiOutbound(ack);
    assert(r.status==Status::Ok&&r.bytes[0]==100&&r.bytes[2]==19&&r.bytes[5]==2&&r.bytes[6]==3);
    for(std::uint8_t slot=5;slot<=28;++slot)assert(UiActiveSlotToNative(*UiActiveSlotToWs(slot))==slot);
    assert(!UiActiveSlotToNative(7)&&!UiActiveSlotToNative(32)&&!UiActiveSlotToWs(4));
    Bytes upload{137,0,14,0,0,0xff,0xff,0xff,0xff,127,0x78,0x56,0x34,0x12};
    r=DecodeUiInbound(upload);assert(r.status==Status::Ok&&r.bytes.empty()&&r.packets.size()==2);
    assert((r.packets[0]==Bytes{98,0,0,255,255,255,255}));
    assert((r.packets[1]==Bytes{98,0,127,0x78,0x56,0x34,0x12}));
    upload[9]=0;assert(DecodeUiInbound(upload).status==Status::Malformed); // duplicate
    upload[9]=255;assert(DecodeUiInbound(upload).status==Status::Ok); // new upper settings index
    upload[9]=127;upload[2]=13;assert(DecodeUiInbound(upload).status==Status::Malformed);
    assert(DecodeUiInbound(Bytes{137,0,4,0}).status==Status::Malformed);
    assert(DecodeUiInbound(Bytes{98,0,0}).status==Status::Unsupported); // WS warehouse lock is not native variable update
    assert(EncodeUiOutbound(Bytes{27,0,4,0}).status==Status::Unsupported); // native spirit != WS wings
    Bytes full(644);full[0]=137;full[2]=0x84;full[3]=2;
    for(unsigned i=0;i<128;++i)full[4+i*5]=static_cast<std::uint8_t>(i);
    r=DecodeUiInbound(full);assert(r.status==Status::Ok&&r.packets.size()==126);
    assert(DecodeUiInbound(Bytes{137,0,9,0,121,1,0,0,0}).status==Status::Unsupported);
    full.push_back(0);assert(DecodeUiInbound(full).status==Status::Malformed);
    Bytes full256(1284);full256[0]=137;full256[2]=4;full256[3]=5;
    for(unsigned i=0;i<256;++i){full256[4+i*5]=static_cast<std::uint8_t>(i);full256[5+i*5]=static_cast<std::uint8_t>(i^0x55);}
    r=DecodeUiInbound(full256);assert(r.status==Status::Ok&&r.packets.size()==254);
    assert(r.packets.back()==Bytes({98,0,255,170,0,0,0}));
    full256[4+255*5]=128;assert(DecodeUiInbound(full256).status==Status::Malformed);

    for(unsigned type=1;type<=4;++type) {
        auto revive=DecodeUiInbound(Bytes{24,0,static_cast<std::uint8_t>(type)});
        assert(revive.status==Status::Ok && revive.bytes.size()==3);
        assert(revive.bytes[2]==(type==4?1:type));
    }
    assert(DecodeUiInbound(Bytes{24,0,0}).status==Status::Unsupported);
    assert(DecodeUiInbound(Bytes{24,0,5}).status==Status::Unsupported);
    assert(DecodeUiInbound(Bytes{24,0}).status==Status::Malformed);
    std::cout<<"WS UI protocol checks passed\n";
}
