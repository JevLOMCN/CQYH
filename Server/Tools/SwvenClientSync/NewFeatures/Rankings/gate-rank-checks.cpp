#include <Windows.h>
#include "std_type.h"
#include "t2c_message.h"
#include "c2t_message.h"
#include "g2c_message.h"
#include "c2g_message.h"
#include "c2m_message.h"
#include "m2c_message.h"
#include "ws_rank_protocol.h"
#include <iostream>
#include <cstdlib>
using namespace cqyh::ws;
unsigned checked=0;void Check(bool ok){checked++;if(!ok)std::exit(1);}uint64_t Get(const std::vector<uint8_t>& b,int off,int count){uint64_t v=0;for(int i=0;i<count;i++)v|=uint64_t(b[off+i])<<(8*i);return v;}template<class T> auto Bytes(const T& t){return std::span(reinterpret_cast<const uint8_t*>(&t),sizeof(T));}
int main(){
for(int type=0;type<89;type++)for(int page:{0,1,499}){std::vector<uint8_t> req(10);req[0]=904&255;req[1]=904>>8;memcpy(req.data()+2,&type,4);memcpy(req.data()+6,&page,4);auto decoded=rank_codec::Decode(req);int native=cqyh::ranking::CurrentNative(type);Check(decoded.status==Status::Ok&&Get(decoded.bytes,2,4)==unsigned(cqyh::ranking::CurrentMarker|(type<<8)|(native<0?255:native))&&Get(decoded.bytes,6,4)==unsigned(page));ExternalMessage::M2C_QUERY_RANKLIST p{};p.wMsg=ExternalMessage::m2c_query_ranklist;p.byRankListType=128|type;p.nTotalPage=cqyh::ranking::CurrentCountMarker|27;p.llKey[0]=123;p.llValue[0]=60;p.wLastRank[0]=400;auto wire=rank_codec::Encode(Bytes(p));Check(wire.status==Status::Ok&&wire.bytes.size()==191&&Get(wire.bytes,0,2)==662&&wire.bytes[2]==type&&Get(wire.bytes,7,4)==27&&Get(wire.bytes,171,2)==400);Check(Get(wire.bytes,91,8)==(type<8?60ull<<56:60ull));}
for(int type=0;type<rlTotal;type++){std::vector<uint8_t> req(10);req[0]=604&255;req[1]=604>>8;memcpy(req.data()+2,&type,4);Check(rank_codec::Decode(req).status==Status::Ok);}
std::vector<uint8_t> identity(74);identity[0]=850&255;identity[1]=850>>8;identity[2]=74;identity[4]=905&255;identity[5]=905>>8;identity[6]=42;identity[42]=6;identity[43]=1;unsigned guild=123456;memcpy(identity.data()+70,&guild,4);auto wire=rank_codec::Encode(identity);Check(wire.status==Status::Ok&&wire.bytes.size()==70&&Get(wire.bytes,0,2)==905&&Get(wire.bytes,2,4)==42&&Get(wire.bytes,66,4)==guild);identity.pop_back();Check(rank_codec::Encode(identity).status==Status::Malformed);
std::vector<uint8_t> bad(10);bad[0]=904&255;bad[1]=904>>8;bad[2]=89;Check(rank_codec::Decode(bad).status==Status::Malformed);bad[2]=10;unsigned page=500;memcpy(bad.data()+6,&page,4);Check(rank_codec::Decode(bad).status==Status::Malformed);
std::cout<<"{\"gate_rank_checks\":"<<checked<<",\"passed\":true,\"gui_verified\":false}"<<std::endl;
}
